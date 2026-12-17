/**
 * @file token_fetcher.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 声网 Token 拉取实现：原生 socket HTTP POST，极小 JSON 解析。
 *        不依赖任何第三方 HTTP/JSON 库（与 local_http_signaler 同级）。
 * @version 0.1
 * @date 2026-08-05
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "token_fetcher.h"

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
#include <utility>

#include "transport/device_sig.h"
#include "ld_log.h"

namespace remote_stream {

    namespace {

        // ── JSON 极小解析器（仅提取字符串值，不依赖第三方库）───────────────────

        // 提取 JSON 中指定 key 的整数值。返回 true 提取成功。
        bool JsonExtractInt(const std::string &s, const char *key, int *out) {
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
            int v = 0;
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

        // 提取 JSON 中指定 key 的 64 位整数值（expires_at 用）。
        bool JsonExtractInt64(const std::string &s, const char *key, int64_t *out) {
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

        // 提取 JSON 中指定 key 的字符串值（处理 JSON 转义 \" \\ \/ \n \t）。
        // 返回 true 提取成功。
        bool JsonExtractString(const std::string &s, const char *key, std::string *out) {
            std::string pat = std::string("\"") + key + "\"";
            auto p = s.find(pat);
            if (p == std::string::npos) return false;
            auto c = s.find(':', p + pat.size());
            if (c == std::string::npos) return false;
            size_t i = c + 1;
            while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
            if (i >= s.size() || s[i] != '"') return false;
            ++i; // skip opening quote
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
                    return true; // closing quote → done
                } else {
                    out->push_back(s[i]);
                    ++i;
                }
            }
            return false; // unterminated string
        }

        // ── URL 解析 ─────────────────────────────────────────────────────────

        struct UrlParts {
            std::string host;
            uint16_t port{80};
            std::string path{"/"};
        };

        // 解析 http://host[:port][/path]。仅支持 http，不支持 https。
        bool ParseUrl(const std::string &url, UrlParts *parts) {
            if (url.compare(0, 8, "https://") == 0) {
                LOGE("[TokenFetch] 不支持 https（当前仅原生 http socket 实现）: %s",
                     url.c_str());
                return false;
            }
            const char *kHttp = "http://";
            size_t start = 0;
            if (url.compare(0, 7, kHttp) == 0) {
                start = 7;
            } else {
                // 无 scheme，直接当 host[:port][/path]
                start = 0;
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

            // 解析 host:port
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

        // ── Socket helpers ────────────────────────────────────────────────────

        // 带超时的 connect
        bool TcpConnect(const std::string &host, uint16_t port, int timeout_ms, int *fd_out) {
            *fd_out = -1;

            // 解析 host（支持 IP 或域名）
            struct hostent *he = gethostbyname(host.c_str());
            if (!he) {
                LOGE("[TokenFetch] DNS 解析失败: %s", host.c_str());
                return false;
            }

            int fd = socket(AF_INET, SOCK_STREAM, 0);
            if (fd < 0) {
                LOGE("[TokenFetch] socket 失败: %s", std::strerror(errno));
                return false;
            }

            // 非阻塞 connect
            int flags = fcntl(fd, F_GETFL, 0);
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);

            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);
            memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);

            int ret = connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
            if (ret < 0 && errno != EINPROGRESS) {
                LOGE("[TokenFetch] connect 失败: %s (%s:%u)", std::strerror(errno), host.c_str(), port);
                close(fd);
                return false;
            }

            if (ret < 0) {
                // 等待可写（连接完成）
                fd_set wfds;
                FD_ZERO(&wfds);
                FD_SET(fd, &wfds);
                timeval tv{};
                tv.tv_sec = timeout_ms / 1000;
                tv.tv_usec = (timeout_ms % 1000) * 1000;
                ret = select(fd + 1, nullptr, &wfds, nullptr, &tv);
                if (ret <= 0) {
                    LOGE("[TokenFetch] connect 超时 (%s:%u)", host.c_str(), port);
                    close(fd);
                    return false;
                }
                // 检查 socket error
                int err = 0;
                socklen_t len = sizeof(err);
                getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len);
                if (err != 0) {
                    LOGE("[TokenFetch] connect 错误: %s (%s:%u)", std::strerror(err), host.c_str(), port);
                    close(fd);
                    return false;
                }
            }

            // 恢复阻塞模式
            fcntl(fd, F_SETFL, flags);

            *fd_out = fd;
            return true;
        }

        // 带超时的 recv（读取直到指定字节数或超时/对端关闭）
        ssize_t RecvTimeout(int fd, char *buf, size_t need, int timeout_ms) {
            size_t got = 0;
            while (got < need) {
                fd_set rfds;
                FD_ZERO(&rfds);
                FD_SET(fd, &rfds);
                timeval tv{};
                tv.tv_sec = timeout_ms / 1000;
                tv.tv_usec = (timeout_ms % 1000) * 1000;
                int ret = select(fd + 1, &rfds, nullptr, nullptr, &tv);
                if (ret <= 0) return -1; // 超时或错误
                ssize_t n = recv(fd, buf + got, need - got, 0);
                if (n > 0) {
                    got += static_cast<size_t>(n);
                    continue;
                }
                if (n == 0) break; // 对端关闭
                if (errno == EINTR) continue;
                return -1;
            }
            return static_cast<ssize_t>(got);
        }

    } // namespace

    int FetchAgoraToken(const TokenFetchRequest &req, AgoraTokenResponse *out,
                        int timeout_ms) {
        if (!out) return -1;
        if (req.server_url.empty()) {
            LOGE("[TokenFetch] server_url 为空");
            return -1;
        }
        if (req.sn.empty()) {
            LOGE("[TokenFetch] sn 为空");
            return -1;
        }

        // 1. 解析 URL
        UrlParts url;
        if (!ParseUrl(req.server_url, &url)) {
            LOGE("[TokenFetch] URL 解析失败: %s", req.server_url.c_str());
            return -1;
        }

        // 2. 生成设备签名鉴权请求体（LD-DEVICE-SIG-V1，仅 4 字段）
        //    签名路径固定为路由路径，不含配置 URL 里的网关前缀（如 /api/dev）。
        std::string body;
        std::string sig_err;
        if (!BuildDeviceAuthBody(req.key_path, kSignPathAgoraToken, req.sn, &body, &sig_err)) {
            LOGE("[TokenFetch] 生成设备签名鉴权失败: %s", sig_err.c_str());
            return -1;
        }
        // 双保险：body 超 2KB 则说明字段值过长或有注入，拒发。
        if (body.size() > 2048) {
            LOGE("[TokenFetch] 请求体过大 (%zu)", body.size());
            return -1;
        }

        // 3. 构建 HTTP 请求
        std::string http_req;
        http_req += "POST " + url.path + " HTTP/1.1\r\n";
        http_req += "Host: " + url.host;
        if (url.port != 80) {
            http_req += ":" + std::to_string(url.port);
        }
        http_req += "\r\n";
        http_req += "Content-Type: application/json\r\n";
        http_req += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        http_req += "Connection: close\r\n";
        http_req += "\r\n";
        http_req += body;

        // 4. TCP connect
        int fd = -1;
        if (!TcpConnect(url.host, url.port, timeout_ms, &fd)) {
            return -2;
        }

        // 5. 发送
        ssize_t sent = send(fd, http_req.data(), http_req.size(), 0);
        if (sent <= 0) {
            LOGE("[TokenFetch] send 失败: %s", std::strerror(errno));
            close(fd);
            return -2;
        }

        // 6. 接收响应
        std::string resp;
        char buf[4096];
        // 读到 headers 结束（\r\n\r\n）
        size_t header_end = std::string::npos;
        while (header_end == std::string::npos) {
            ssize_t n = RecvTimeout(fd, buf, sizeof(buf), timeout_ms);
            if (n <= 0) {
                LOGE("[TokenFetch] recv headers 失败");
                close(fd);
                return -2;
            }
            resp.append(buf, static_cast<size_t>(n));
            if (resp.size() > 64 * 1024) { // 64KB 上限
                LOGE("[TokenFetch] 响应头过大");
                close(fd);
                return -2;
            }
            header_end = resp.find("\r\n\r\n");
        }

        // 解析状态行
        size_t eol0 = resp.find("\r\n");
        if (eol0 == std::string::npos) {
            LOGE("[TokenFetch] 响应格式异常");
            close(fd);
            return -2;
        }
        std::string status_line = resp.substr(0, eol0);
        if (status_line.find("200") == std::string::npos) {
            LOGE("[TokenFetch] HTTP 状态非 200: %s", status_line.c_str());
            close(fd);
            return -2;
        }

        // 解析 Content-Length（大小写不敏感）
        std::string headers = resp.substr(0, header_end);
        size_t content_length = 0;
        {
            const std::string needle = "content-length:";
            for (size_t i = 0; i + needle.size() <= headers.size(); ++i) {
                bool match = true;
                for (size_t j = 0; j < needle.size(); ++j) {
                    if (std::tolower(static_cast<unsigned char>(headers[i + j])) != needle[j]) {
                        match = false;
                        break;
                    }
                }
                if (!match) continue;
                size_t colon = i + needle.size() - 1;
                size_t eol = headers.find("\r\n", colon);
                if (eol == std::string::npos) break;
                content_length = static_cast<size_t>(
                    strtoul(headers.substr(colon + 1, eol - colon - 1).c_str(), nullptr, 10));
                break;
            }
        }

        // 续读 body 到 content_length
        std::string body_resp = resp.substr(header_end + 4);
        if (body_resp.size() < content_length) {
            size_t need = content_length - body_resp.size();
            std::string rest(need, '\0');
            ssize_t got = RecvTimeout(fd, &rest[0], need, timeout_ms);
            if (got <= 0 || static_cast<size_t>(got) < need) {
                LOGE("[TokenFetch] recv body 失败: got=%zd need=%zu", got, need);
                close(fd);
                return -2;
            }
            body_resp.append(rest, 0, static_cast<size_t>(got));
        } else if (body_resp.size() > content_length) {
            body_resp.resize(content_length);
        }
        close(fd);

        // 7. 解析 JSON 响应（敏感信息：不得整包打印响应体）
        int code = -99;
        if (!JsonExtractInt(body_resp, "code", &code)) {
            LOGE("[TokenFetch] 响应缺少 code 字段");
            return -4;
        }

        if (code != 0) {
            std::string msg, request_id;
            JsonExtractString(body_resp, "msg", &msg);
            JsonExtractString(body_resp, "request_id", &request_id);
            if (code == 30010) {
                LOGE("[TokenFetch] 设备请求已过期 code=30010（设备时间与服务器偏差 >300s，"
                     "请先 NTP 校时） request_id=%s",
                     request_id.empty() ? "-" : request_id.c_str());
            } else {
                LOGE("[TokenFetch] Token 服务返回错误 code=%d: %s (request_id=%s)",
                     code, msg.empty() ? "unknown" : msg.c_str(),
                     request_id.empty() ? "-" : request_id.c_str());
            }
            return -3;
        }

        // 定位 "data":{...}（响应字段均在 data 内）
        auto data_pos = body_resp.find("\"data\"");
        if (data_pos == std::string::npos) {
            LOGE("[TokenFetch] 响应缺少 data 字段");
            return -4;
        }
        auto brace = body_resp.find('{', data_pos);
        if (brace == std::string::npos) {
            LOGE("[TokenFetch] data 字段格式错误");
            return -4;
        }
        std::string data_obj = body_resp.substr(brace);

        AgoraTokenResponse rsp;
        if (!JsonExtractString(data_obj, "token", &rsp.token)) {
            LOGE("[TokenFetch] 响应缺少 token 字段");
            return -4;
        }
        if (rsp.token.empty()) {
            LOGE("[TokenFetch] token 为空");
            return -4;
        }
        JsonExtractString(data_obj, "channel_name", &rsp.channel_name);
        JsonExtractString(data_obj, "uid", &rsp.uid);
        JsonExtractString(data_obj, "rtm_user_id", &rsp.rtm_user_id);
        JsonExtractInt(data_obj, "expires_in", &rsp.expires_in);
        JsonExtractInt64(data_obj, "expires_at", &rsp.expires_at);
        if (rsp.expires_at <= 0 && rsp.expires_in > 0) {
            rsp.expires_at = static_cast<int64_t>(std::time(nullptr)) + rsp.expires_in;
        }

        LOGI("[TokenFetch] 成功获取 token (len=%zu, expires_in=%ds, expires_at=%lld, "
             "channel=%s, uid=%s, rtm_user=%s)",
             rsp.token.size(), rsp.expires_in, static_cast<long long>(rsp.expires_at),
             rsp.channel_name.empty() ? "-" : rsp.channel_name.c_str(),
             rsp.uid.empty() ? "-" : rsp.uid.c_str(),
             rsp.rtm_user_id.empty() ? "-" : rsp.rtm_user_id.c_str());

        *out = std::move(rsp);
        return 0;
    }

} // namespace remote_stream
