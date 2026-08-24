/**
 * @file zego_token_provider.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief Zego Token 提供者实现：原生 socket HTTP POST 拉取临时 token，
 *        纯 C++ 标准库 + md5（libmpc），零第三方依赖（对齐 agora/token_fetcher 约定）。
 * @version 0.1
 * @date 2026-08-15
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "zego_token_provider.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <ctime>
#include <string>

#include "app/app_config.h"
#include "ld_log.h"
#include "md5.h"

namespace remote_stream {

    namespace {

        // ── JSON 极小解析（仅提取字符串/整数值，不依赖第三方库）────────────────

        bool JsonExtractInt(const std::string &s, const char *key, int *out) {
            std::string pat = std::string("\"") + key + "\"";
            auto p = s.find(pat);
            if (p == std::string::npos) return false;
            auto c = s.find(':', p + pat.size());
            if (c == std::string::npos) return false;
            size_t i = c + 1;
            while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
            int v = 0;
            bool any = false;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
                v = v * 10 + (s[i] - '0');
                ++i;
                any = true;
            }
            if (!any) return false;
            *out = v;
            return true;
        }

        bool JsonExtractString(const std::string &s, const char *key, std::string *out) {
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

        // ── HTTP POST（http://host[:port]/path，不支持 https）───────────────────

        // 向 Zego Token 服务拉取临时 token。与 Agora token 服务同约定：
        //   请求: POST JSON {"sn":"...","verification_token":"md5(sn+ts)+ts","room_id":"..."}
        //   响应: {"code":0,"token":"...","expires_in":86400}
        // 返回 token 字符串；失败返回空串。expires_in 经指针带回（服务端未返回时保持 0）。
        std::string FetchZegoToken(const std::string &server_url, const std::string &sn,
                                   const std::string &room_id, int timeout_ms,
                                   int *expires_in_out = nullptr) {
            if (server_url.empty() || sn.empty()) {
                LOGE("[ZegoToken] server_url 或 sn 为空");
                return {};
            }

            // 解析 URL
            std::string host;
            uint16_t port = 80;
            std::string path = "/";
            {
                std::string rest = server_url;
                if (rest.compare(0, 7, "http://") == 0) rest = rest.substr(7);
                size_t ps = rest.find('/');
                std::string hostport = (ps == std::string::npos) ? rest : rest.substr(0, ps);
                if (ps != std::string::npos) path = rest.substr(ps);
                size_t colon = hostport.find(':');
                if (colon != std::string::npos) {
                    host = hostport.substr(0, colon);
                    port = static_cast<uint16_t>(strtoul(hostport.substr(colon + 1).c_str(), nullptr, 10));
                } else {
                    host = hostport;
                }
                if (host.empty()) {
                    LOGE("[ZegoToken] URL 解析失败: %s", server_url.c_str());
                    return {};
                }
            }

            // 生成 verification_token = md5(sn + timestamp) + timestamp
            auto ts = static_cast<int64_t>(std::time(nullptr));
            std::string ts_str = std::to_string(ts);
            MD5 md5;
            char *hash_hex = md5.digestString(const_cast<char *>((sn + ts_str).c_str()));
            std::string verification_token = std::string(hash_hex) + ts_str;

            // 构建请求体（手工拼接；>2KB 拒发防异常字段）
            std::string body = "{\"sn\":\"" + sn + "\",\"verification_token\":\"" + verification_token + "\"";
            if (!room_id.empty()) {
                body += ",\"room_id\":\"" + room_id + "\"";
            }
            body += "}";
            if (body.size() > 2048) {
                LOGE("[ZegoToken] 请求体过大 (%zu)", body.size());
                return {};
            }

            std::string http_req;
            http_req += "POST " + path + " HTTP/1.1\r\n";
            http_req += "Host: " + host;
            if (port != 80) http_req += ":" + std::to_string(port);
            http_req += "\r\nContent-Type: application/json\r\n";
            http_req += "Content-Length: " + std::to_string(body.size()) + "\r\n";
            http_req += "Connection: close\r\n\r\n";
            http_req += body;

            // DNS + 非阻塞 connect
            struct hostent *he = gethostbyname(host.c_str());
            if (!he) {
                LOGE("[ZegoToken] DNS 解析失败: %s", host.c_str());
                return {};
            }
            int fd = socket(AF_INET, SOCK_STREAM, 0);
            if (fd < 0) {
                LOGE("[ZegoToken] socket 失败: %s", std::strerror(errno));
                return {};
            }
            int flags = fcntl(fd, F_GETFL, 0);
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);
            memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);
            int ret = connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
            if (ret < 0 && errno == EINPROGRESS) {
                fd_set wfds;
                FD_ZERO(&wfds);
                FD_SET(fd, &wfds);
                timeval tv{};
                tv.tv_sec = timeout_ms / 1000;
                tv.tv_usec = (timeout_ms % 1000) * 1000;
                ret = select(fd + 1, nullptr, &wfds, nullptr, &tv);
                if (ret <= 0) {
                    LOGE("[ZegoToken] connect 超时 (%s:%u)", host.c_str(), port);
                    close(fd);
                    return {};
                }
                int err = 0;
                socklen_t len = sizeof(err);
                getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len);
                if (err != 0) {
                    LOGE("[ZegoToken] connect 错误: %s (%s:%u)", std::strerror(err), host.c_str(), port);
                    close(fd);
                    return {};
                }
            } else if (ret < 0) {
                LOGE("[ZegoToken] connect 失败: %s (%s:%u)", std::strerror(errno), host.c_str(), port);
                close(fd);
                return {};
            }
            fcntl(fd, F_SETFL, flags); // 恢复阻塞

            // 发送 + 读全量响应（Connection: close，读到 EOF）
            if (send(fd, http_req.data(), http_req.size(), 0) <= 0) {
                LOGE("[ZegoToken] send 失败: %s", std::strerror(errno));
                close(fd);
                return {};
            }
            std::string resp;
            char buf[4096];
            while (true) {
                fd_set rfds;
                FD_ZERO(&rfds);
                FD_SET(fd, &rfds);
                timeval tv{};
                tv.tv_sec = timeout_ms / 1000;
                tv.tv_usec = (timeout_ms % 1000) * 1000;
                int sr = select(fd + 1, &rfds, nullptr, nullptr, &tv);
                if (sr <= 0) break; // 超时/错误
                ssize_t n = recv(fd, buf, sizeof(buf), 0);
                if (n <= 0) break;
                resp.append(buf, static_cast<size_t>(n));
                if (resp.size() > 64 * 1024) {
                    LOGE("[ZegoToken] 响应过大");
                    close(fd);
                    return {};
                }
            }
            close(fd);

            // 状态行 + body 分离
            size_t header_end = resp.find("\r\n\r\n");
            if (header_end == std::string::npos) {
                LOGE("[ZegoToken] 响应格式异常");
                return {};
            }
            std::string status_line = resp.substr(0, resp.find("\r\n"));
            if (status_line.find("200") == std::string::npos) {
                LOGE("[ZegoToken] HTTP 状态非 200: %s", status_line.c_str());
                return {};
            }
            std::string body_resp = resp.substr(header_end + 4);

            int code = -99;
            if (!JsonExtractInt(body_resp, "code", &code) || code != 0) {
                std::string msg;
                JsonExtractString(body_resp, "msg", &msg);
                LOGE("[ZegoToken] Token 服务返回错误 code=%d: %s", code,
                     msg.empty() ? "unknown" : msg.c_str());
                return {};
            }
            std::string token;
            if (!JsonExtractString(body_resp, "token", &token) || token.empty()) {
                LOGE("[ZegoToken] 响应缺少 token 字段");
                return {};
            }
            int expires_in = 0;
            JsonExtractInt(body_resp, "expires_in", &expires_in);
            if (expires_in_out) *expires_in_out = expires_in;
            LOGI("[ZegoToken] 成功获取 token (len=%zu, expires_in=%ds)", token.size(), expires_in);
            return token;
        }

    } // namespace

    // ── 凭证获取 ──────────────────────────────────────────────────

    bool ZegoTokenProvider::CanFetch(const AppConfig &cfg) const {
        return !cfg.zego.token_server_url.empty();
    }

    int ZegoTokenProvider::Fetch(const AppConfig &cfg, TokenCredentials *out,
                                 int timeout_ms) {
        if (!out) return -1;
        // 使用服务端下发的真实 expires_in（缺省回退 24h），供上层到期前主动续期
        int expires_in = 0;
        std::string token_str =
            FetchZegoToken(cfg.zego.token_server_url, cfg.sn, cfg.zego.room_id, timeout_ms,
                           &expires_in);
        if (token_str.empty()) return -2;
        if (expires_in <= 0) expires_in = 86400;

        out->token = token_str;
        out->expires_in = expires_in;
        out->expires_at = static_cast<int64_t>(std::time(nullptr)) + expires_in;
        return 0;
    }

    // ── 凭证管理 ──────────────────────────────────────────────────

    void ZegoTokenProvider::ApplyCredentials(const TokenCredentials &cred,
                                             AppConfig &cfg) {
        if (!cred.token.empty()) cfg.zego.token = cred.token;
    }

    bool ZegoTokenProvider::HasConfigCredentials(const AppConfig &cfg) const {
        // AppSign 鉴权模式下无需 token（token 空即视为满足）
        return !cfg.zego.token.empty() || !cfg.zego.app_sign.empty();
    }

    std::string ZegoTokenProvider::CredentialFingerprint(const AppConfig &cfg) const {
        return cfg.zego.token + "|" + cfg.zego.license + "|" + cfg.zego.app_id;
    }

    std::string ZegoTokenProvider::GetPrimaryToken(const AppConfig &cfg) const {
        return cfg.zego.token;
    }

    bool ZegoTokenProvider::IsTokenOnlyChange(const AppConfig &cfg,
                                              const std::string &prev_primary) const {
        // Zego: "仅 token 变更" = zego.token 变了但 app_id/license 未变（可走 UpdateToken 重登）
        return cfg.zego.token != prev_primary && !cfg.zego.token.empty();
    }

    // ── 校验 / 日志 ──────────────────────────────────────────────────

    std::string ZegoTokenProvider::ValidateConfig(const AppConfig &cfg) const {
        if (cfg.zego.app_id.empty()) {
            return "Zego 后端需要 App ID，请在 remote_stream.yaml 中设置 zego_app_id";
        }
        if (cfg.zego.app_sign.empty() && cfg.zego.token.empty()) {
            return "Zego 后端需要鉴权凭证：zego_app_sign 或 zego_token 至少其一";
        }
        return "";
    }

    std::string ZegoTokenProvider::StartupLogLine(const AppConfig &cfg) const {
        return "app_id=" + cfg.zego.app_id + " room=" + cfg.zego.room_id + " stream=" + cfg.zego.stream_id;
    }

} // namespace remote_stream
