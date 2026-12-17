/**
 * @file kvs_token_provider.cpp
 * @brief KVS Token 提供者：HTTP POST → STS 凭证接口 → 获取临时 AWS 凭证。
 *        纯原生 socket + 极小 JSON 解析，零外部依赖。
 */

#include "kvs_token_provider.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <string>

#include "app/app_config.h"
#include "ld_log.h"
#include "transport/device_sig.h"

namespace remote_stream {

    namespace {

        // ── 极小 JSON 解析器（仅提取字符串/整数值，不依赖第三方库）─────────────

        // 提取 JSON 中指定 key 的整数值
        bool JsonGetInt(const std::string &s, const char *key, int64_t *out) {
            std::string pat = std::string("\"") + key + "\"";
            auto p = s.find(pat);
            if (p == std::string::npos) return false;
            auto c = s.find(':', p + pat.size());
            if (c == std::string::npos) return false;
            size_t i = c + 1;
            while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
            bool neg = false;
            if (i < s.size() && s[i] == '-') {
                neg = true;
                ++i;
            }
            int64_t v = 0;
            bool any = false;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
                v = v * 10 + (s[i] - '0');
                ++i;
                any = true;
            }
            if (!any) return false;
            *out = neg ? -v : v;
            return true;
        }

        // 提取 JSON 中指定 key 的字符串值（处理转义）
        bool JsonGetStr(const std::string &s, const char *key, std::string *out) {
            std::string pat = std::string("\"") + key + "\"";
            auto p = s.find(pat);
            if (p == std::string::npos) return false;
            auto c = s.find(':', p + pat.size());
            if (c == std::string::npos) return false;
            size_t i = c + 1;
            while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
            if (i >= s.size() || s[i] != '"') return false;
            ++i;
            out->clear();
            while (i < s.size()) {
                if (s[i] == '\\' && i + 1 < s.size()) {
                    switch (s[i + 1]) {
                    case '"': out->push_back('"'); break;
                    case '\\': out->push_back('\\'); break;
                    case '/': out->push_back('/'); break;
                    case 'n': out->push_back('\n'); break;
                    case 't': out->push_back('\t'); break;
                    default: out->push_back(s[i + 1]); break;
                    }
                    i += 2;
                } else if (s[i] == '"') {
                    return true;
                } else {
                    out->push_back(s[i]);
                    ++i;
                }
            }
            return false;
        }

        // ── URL 解析 ───────────────────────────────────────────────────────────

        struct UrlParts {
            std::string host;
            uint16_t port{80};
            std::string path{"/"};
        };

        bool ParseUrl(const std::string &url, UrlParts *parts) {
            if (url.compare(0, 8, "https://") == 0) {
                LOGE("[KvsFetch] 不支持 https（当前仅原生 http socket 实现）: %s",
                     url.c_str());
                return false;
            }
            size_t start = 0;
            if (url.compare(0, 7, "http://") == 0) {
                start = 7;
            }
            size_t path_start = url.find('/', start);
            std::string hostport;
            if (path_start == std::string::npos) {
                hostport = url.substr(start);
                parts->path = "/";
            } else {
                hostport = url.substr(start, path_start - start);
                parts->path = url.substr(path_start);
            }
            size_t colon = hostport.find(':');
            if (colon != std::string::npos) {
                parts->host = hostport.substr(0, colon);
                parts->port = static_cast<uint16_t>(
                    strtoul(hostport.substr(colon + 1).c_str(), nullptr, 10));
            } else {
                parts->host = hostport;
                parts->port = 80;
            }
            return !parts->host.empty();
        }

        // ── TCP connect（带超时）────────────────────────────────────────────────

        bool TcpConnect(const std::string &host, uint16_t port, int timeout_ms, int *fd_out) {
            *fd_out = -1;
            struct hostent *he = gethostbyname(host.c_str());
            if (!he) {
                LOGE("[KvsFetch] DNS 解析失败: %s", host.c_str());
                return false;
            }
            int fd = socket(AF_INET, SOCK_STREAM, 0);
            if (fd < 0) {
                LOGE("[KvsFetch] socket 失败: %s", std::strerror(errno));
                return false;
            }
            int flags = fcntl(fd, F_GETFL, 0);
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);
            memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);
            int ret = connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
            if (ret < 0 && errno != EINPROGRESS) {
                LOGE("[KvsFetch] connect 失败: %s", std::strerror(errno));
                close(fd);
                return false;
            }
            if (ret < 0) {
                fd_set wfds;
                FD_ZERO(&wfds);
                FD_SET(fd, &wfds);
                timeval tv{};
                tv.tv_sec = timeout_ms / 1000;
                tv.tv_usec = (timeout_ms % 1000) * 1000;
                ret = select(fd + 1, nullptr, &wfds, nullptr, &tv);
                if (ret <= 0) {
                    LOGE("[KvsFetch] connect 超时");
                    close(fd);
                    return false;
                }
                int err = 0;
                socklen_t len = sizeof(err);
                getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len);
                if (err != 0) {
                    LOGE("[KvsFetch] connect 错误: %s", std::strerror(err));
                    close(fd);
                    return false;
                }
            }
            fcntl(fd, F_SETFL, flags);
            *fd_out = fd;
            return true;
        }

        // 生成设备鉴权已在 device_sig.cpp（LD-DEVICE-SIG-V1）统一实现

    } // namespace

    bool KvsTokenProvider::CanFetch(const AppConfig &cfg) const {
        return !cfg.kvs.credential_url.empty() && !cfg.sn.empty();
    }

    int KvsTokenProvider::Fetch(const AppConfig &cfg, TokenCredentials *out,
                                int timeout_ms) {
        if (cfg.kvs.credential_url.empty()) {
            LOGE("[KvsFetch] credential_url 为空");
            return -1;
        }

        // 1. 获取设备 SN
        std::string sn = cfg.sn;
        if (sn.empty()) {
            LOGE("[KvsFetch] 设备 SN 为空（请在 remote_stream.yaml 中配置 sn 或由 RemoteStreamService 注入）");
            return -1;
        }

        // 2. 解析 URL
        UrlParts url;
        if (!ParseUrl(cfg.kvs.credential_url, &url)) {
            LOGE("[KvsFetch] URL 解析失败: %s", cfg.kvs.credential_url.c_str());
            return -1;
        }

        // 3. 构建设备签名鉴权请求体（LD-DEVICE-SIG-V1，仅 4 字段：
        //    sn/timestamp/nonce/signature；KVS 接口拒绝任何额外字段）
        //    签名路径固定为路由路径，不含配置 URL 里的网关前缀（如 /api/dev）。
        std::string body;
        std::string sig_err;
        if (!BuildDeviceAuthBody(cfg.device_key_path, kSignPathKvsCredential, sn,
                                 &body, &sig_err)) {
            LOGE("[KvsFetch] 生成设备签名鉴权失败: %s", sig_err.c_str());
            return -1;
        }

        // 4. 构建 HTTP 请求
        std::string http_req;
        http_req += "POST " + url.path + " HTTP/1.1\r\n";
        http_req += "Host: " + url.host;
        if (url.port != 80) http_req += ":" + std::to_string(url.port);
        http_req += "\r\n";
        http_req += "Content-Type: application/json\r\n";
        http_req += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        http_req += "Connection: close\r\n";
        http_req += "\r\n";
        http_req += body;

        // 6. TCP connect
        int fd = -1;
        if (!TcpConnect(url.host, url.port, timeout_ms, &fd)) return -1;

        // 7. 发送
        ssize_t sent = send(fd, http_req.data(), http_req.size(), 0);
        if (sent <= 0) {
            LOGE("[KvsFetch] send 失败: %s", std::strerror(errno));
            close(fd);
            return -1;
        }

        // 8. 接收响应（select 超时保护，防止服务端挂起时主循环永久阻塞）
        std::string resp;
        char buf[4096];
        size_t header_end = std::string::npos;
        while (header_end == std::string::npos) {
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(fd, &rfds);
            timeval tv{timeout_ms / 1000, (timeout_ms % 1000) * 1000};
            if (select(fd + 1, &rfds, nullptr, nullptr, &tv) <= 0) {
                LOGE("[KvsFetch] 读响应头超时");
                close(fd);
                return -1;
            }
            ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) {
                LOGE("[KvsFetch] recv 失败");
                close(fd);
                return -1;
            }
            resp.append(buf, static_cast<size_t>(n));
            if (resp.size() > 64 * 1024) {
                LOGE("[KvsFetch] 响应过大");
                close(fd);
                return -1;
            }
            header_end = resp.find("\r\n\r\n");
        }

        // 解析状态行
        size_t eol0 = resp.find("\r\n");
        if (eol0 == std::string::npos) {
            LOGE("[KvsFetch] 响应格式异常");
            close(fd);
            return -1;
        }
        std::string status_line = resp.substr(0, eol0);
        if (status_line.find("200") == std::string::npos) {
            LOGE("[KvsFetch] HTTP 状态非 200: %s", status_line.c_str());
            close(fd);
            return -1;
        }

        // 解析 Content-Length（有则按量收齐，避免 100ms 静默判结束把慢网络下的 body 截断）
        size_t content_length = std::string::npos;
        {
            std::string headers = resp.substr(0, header_end);
            auto p = headers.find("Content-Length:");
            if (p != std::string::npos) {
                content_length = static_cast<size_t>(
                    strtoull(headers.c_str() + p + 15, nullptr, 10));
            }
        }

        // 按 Content-Length 收齐 body（未知长度则读至对端关闭/读超时）
        std::string body_resp = resp.substr(header_end + 4);
        while (content_length == std::string::npos || body_resp.size() < content_length) {
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(fd, &rfds);
            timeval tv{timeout_ms / 1000, (timeout_ms % 1000) * 1000};
            if (select(fd + 1, &rfds, nullptr, nullptr, &tv) <= 0) break;
            ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) break;
            body_resp.append(buf, static_cast<size_t>(n));
            if (body_resp.size() > 256 * 1024) break; // 防御异常超大响应
        }
        close(fd);

        if (content_length != std::string::npos && body_resp.size() < content_length) {
            LOGE("[KvsFetch] 响应体不完整: got=%zu expect=%zu",
                 body_resp.size(), content_length);
            return -1;
        }

        // 9. 解析 JSON 响应: {"code":0, "data":{...}}
        //    注意：响应含 STS 临时凭证（敏感信息），不得整包打印日志。
        int64_t code = -99;
        if (!JsonGetInt(body_resp, "code", &code) || code != 0) {
            std::string msg, request_id;
            JsonGetStr(body_resp, "msg", &msg);
            JsonGetStr(body_resp, "request_id", &request_id);
            LOGE("[KvsFetch] 接口返回错误 code=%lld: %s (request_id=%s)",
                 (long long)code, msg.empty() ? "unknown" : msg.c_str(),
                 request_id.empty() ? "-" : request_id.c_str());
            return -1;
        }

        // 定位 "data":{...}
        auto data_pos = body_resp.find("\"data\"");
        if (data_pos == std::string::npos) {
            LOGE("[KvsFetch] 响应缺少 data 字段");
            return -1;
        }
        auto brace = body_resp.find('{', data_pos);
        if (brace == std::string::npos) {
            LOGE("[KvsFetch] data 字段格式错误");
            return -1;
        }
        std::string data_obj = body_resp.substr(brace);

        // 提取凭证字段
        if (!JsonGetStr(data_obj, "access_key_id", &out->access_key)) {
            LOGE("[KvsFetch] 响应缺少 access_key_id");
            return -1;
        }
        if (!JsonGetStr(data_obj, "secret_access_key", &out->secret_key)) {
            LOGE("[KvsFetch] 响应缺少 secret_access_key");
            return -1;
        }
        if (!JsonGetStr(data_obj, "session_token", &out->session_token)) {
            LOGE("[KvsFetch] 响应缺少 session_token");
            return -1;
        }
        int64_t expires_at = 0, expires_in = 0;
        JsonGetInt(data_obj, "expires_at", &expires_at);
        JsonGetInt(data_obj, "expires_in", &expires_in);
        // 归一化：服务端只回相对秒数 expires_in 时，换算为 Unix 秒到期时间戳。
        // 保证 credential_expiration 恒为 Unix 秒（AppController 时间驱动刷新用
        // system_clock 秒比较；传输层传给 SDK 时再换算 100ns）。
        if (expires_at <= 0 && expires_in > 0) {
            expires_at = static_cast<int64_t>(std::time(nullptr)) + expires_in;
        }
        out->expires_at = expires_at;
        out->expires_in = static_cast<int>(expires_in);

        // 提取区域和频道名（KVS 传输需要）
        JsonGetStr(data_obj, "region_name", &out->region);
        JsonGetStr(data_obj, "channel_name", &out->channel_name);

        LOGI("[KvsFetch] 成功获取 STS 凭证: access_key_len=%zu region=%s channel=%s expires_in=%llds",
             out->access_key.size(),
             out->region.c_str(), out->channel_name.c_str(),
             (long long)expires_in);

        return 0;
    }

    void KvsTokenProvider::ApplyCredentials(const TokenCredentials &cred,
                                            AppConfig &cfg) {
        if (!cred.access_key.empty()) cfg.kvs.access_key = cred.access_key;
        if (!cred.secret_key.empty()) cfg.kvs.secret_key = cred.secret_key;
        if (!cred.session_token.empty()) cfg.kvs.session_token = cred.session_token;
        if (cred.expires_at > 0) cfg.kvs.credential_expiration = static_cast<uint64_t>(cred.expires_at);
        if (!cred.region.empty()) cfg.kvs.region = cred.region;
        if (!cred.channel_name.empty()) cfg.kvs.channel_name = cred.channel_name;
    }

    bool KvsTokenProvider::HasConfigCredentials(const AppConfig &cfg) const {
        // IoT 证书模式：凭证由传输层经 createLwsIotCredentialProvider 自行换取，
        // 应用层无需 STS Pull，视为已配置（避免 EnsureCredentials 误入拉取分支）。
        if (!cfg.kvs.iot_endpoint.empty() && !cfg.kvs.iot_cert_path.empty() && !cfg.kvs.iot_private_key_path.empty()) {
            return true;
        }
        return !cfg.kvs.access_key.empty() && !cfg.kvs.secret_key.empty() && !cfg.kvs.session_token.empty();
    }

    std::string KvsTokenProvider::CredentialFingerprint(
        const AppConfig &cfg) const {
        return cfg.kvs.access_key + "|" + cfg.kvs.secret_key + "|" + cfg.kvs.session_token;
    }

    std::string KvsTokenProvider::GetPrimaryToken(
        const AppConfig &cfg) const {
        return cfg.kvs.access_key;
    }

    int64_t KvsTokenProvider::CredentialExpiration(
        const AppConfig &cfg) const {
        return static_cast<int64_t>(cfg.kvs.credential_expiration);
    }

    bool KvsTokenProvider::IsTokenOnlyChange(
        const AppConfig &cfg, const std::string &prev_primary) const {
        return cfg.kvs.access_key != prev_primary && !cfg.kvs.access_key.empty();
    }

} // namespace remote_stream
