/**
 * @file ice_server_fetcher.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief GET /ice-servers 实现，支持 https（OpenSSL TLS）与明文 http。仅 self_webrtc 跨网后端用。
 *
 *        为什么手写而非引 libcurl：仓库无 libcurl、风格倾向零新依赖（LocalHttpSignaler
 *        即手写 HTTP server）。OpenSSL 已是 libdatachannel 的依赖，这里复用。
 *
 *        CA 验证：SSL_CTX_load_verify_locations 显式加载 /etc/ssl/certs/ca-certificates.crt。
 *        设备 libcrypto 的 openssldir 泄漏成构建机路径（/mnt/d/...），默认查不到证书 →
 *        wss 早期出现的 "unknown CA"。显式加载绕开 openssldir，生产正解。
 * @version 0.1
 * @date 2026-07-11
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "ice_server_fetcher.h"

#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cctype>
#include <cerrno>
#include <cstring>
#include <string>
#include <vector>

#include "json_util.h"
#include "ld_log.h"

namespace remote_stream {

    static const char *kTag = "IceServerFetcher";

    // 设备 CA bundle（标准 ca-certificates 包内容，含 ISRG Root X1）。
    static const char *kCaBundle = "/etc/ssl/certs/ca-certificates.crt";

    // 解析 http(s)://host[:port]/path → {is_tls, host, port, path}。失败返回 false。
    static bool ParseIceUrl(const std::string &url, bool &is_tls, std::string &host,
                            uint16_t &port, std::string &path) {
        if (url.compare(0, 7, "http://") == 0) {
            is_tls = false;
        } else if (url.compare(0, 8, "https://") == 0) {
            is_tls = true;
        } else {
            return false;
        }
        std::string rest = url.substr(is_tls ? 8 : 7);
        // host[:port] 到首个 '/'
        auto slash = rest.find('/');
        std::string authority = (slash == std::string::npos) ? rest : rest.substr(0, slash);
        path = (slash == std::string::npos) ? "/" : rest.substr(slash);
        port = is_tls ? 443 : 80;
        auto colon = authority.rfind(':');
        if (colon != std::string::npos) {
            host = authority.substr(0, colon);
            try {
                port = static_cast<uint16_t>(std::stoi(authority.substr(colon + 1)));
            } catch (...) { return false; }
        } else {
            host = authority;
        }
        return !host.empty();
    }

    // 阻塞 connect，带 SO_SNDTIMEO 超时（Linux connect 遵循之）。返回 fd 或 -1。
    static int ConnectWithTimeout(const std::string &host, uint16_t port, int timeout_sec) {
        struct addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        struct addrinfo *res = nullptr;
        auto port_str = std::to_string(port);
        if (getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) return -1;
        int fd = -1;
        for (struct addrinfo *p = res; p; p = p->ai_next) {
            fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (fd < 0) continue;
            timeval tv{timeout_sec, 0};
            setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
            setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
            if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) break;
            close(fd);
            fd = -1;
        }
        freeaddrinfo(res);
        return fd;
    }

    // 读完整 HTTP 响应（Connection: close，服务端发完即关）。返回全部字节。
    static std::string ReadAll(SSL *ssl) {
        std::string data;
        char buf[4096];
        for (;;) {
            int n = SSL_read(ssl, buf, sizeof(buf));
            if (n > 0) {
                data.append(buf, static_cast<size_t>(n));
                continue;
            }
            int err = SSL_get_error(ssl, n);
            if (err == SSL_ERROR_ZERO_RETURN) break; // 对端关闭，正常结束
            if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) continue;
            break; // 超时/错误，用已读到的内容兜底
        }
        return data;
    }

    // 读完整 HTTP 响应（裸 TCP，Connection: close）。返回全部字节。
    static std::string ReadAllFd(int fd) {
        std::string data;
        char buf[4096];
        for (;;) {
            ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n > 0) {
                data.append(buf, static_cast<size_t>(n));
                continue;
            }
            if (n == 0) break;                                     // 对端关闭，正常结束
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue; // 读超时，用已读内容兜底
            break;
        }
        return data;
    }
    static std::string ExtractBody(const std::string &resp) {
        auto sep = resp.find("\r\n\r\n");
        if (sep == std::string::npos) return "";
        std::string headers = resp.substr(0, sep);
        std::string body = resp.substr(sep + 4);

        // 大小写不敏感找 Content-Length
        std::string lower = headers;
        for (auto &c : lower) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        auto pos = lower.find("content-length:");
        if (pos != std::string::npos) {
            auto colon = lower.find(':', pos);
            auto eol = lower.find("\r\n", colon);
            try {
                size_t len = static_cast<size_t>(std::stoul(lower.substr(colon + 1, eol - colon - 1)));
                if (body.size() >= len) body.resize(len);
            } catch (...) {}
        }
        return body;
    }

    // minijson 解析 {iceServers:[{urls:[...], username?, credential?}], ttl}。
    // 全量打印每条 server 的 URL 和凭证状态。
    static std::vector<IceServerCfg> ParseIceServers(const std::string &body) {
        std::vector<IceServerCfg> out;
        auto root = minijson::Parse(body);
        if (!root || root->type != minijson::Value::Obj) return out;
        const auto *arr = minijson::Find(*root, "iceServers");
        if (!arr || arr->type != minijson::Value::Arr) return out;
        for (const auto &elem : arr->arr) {
            if (!elem || elem->type != minijson::Value::Obj) continue;
            IceServerCfg srv;
            if (const auto *urls = minijson::Find(*elem, "urls")) {
                if (urls->type == minijson::Value::Arr) {
                    for (const auto &u : urls->arr) srv.urls.push_back(minijson::AsString(u.get()));
                } else if (urls->type == minijson::Value::Str) {
                    srv.urls.push_back(urls->str);
                }
            }
            srv.username = minijson::AsString(minijson::Find(*elem, "username"));
            srv.credential = minijson::AsString(minijson::Find(*elem, "credential"));
            if (!srv.urls.empty()) out.push_back(std::move(srv));
        }

        // —— 全量打印解析结果（含脱敏凭证）——
        LOGI("[%s] ---- ICE servers 解析结果 (共 %zu 条) ----", kTag, out.size());
        for (size_t i = 0; i < out.size(); ++i) {
            std::string urls_str;
            for (size_t j = 0; j < out[i].urls.size(); ++j) {
                if (j > 0) urls_str += ", ";
                urls_str += out[i].urls[j];
            }
            LOGI("[%s]   [%zu] urls=[%s]  username=%s  credential=%s", kTag, i,
                 urls_str.c_str(),
                 out[i].username.empty() ? "(空)" : out[i].username.c_str(),
                 out[i].credential.empty() ? "(空)" : "(已设置)");
        }
        return out;
    }

    std::vector<IceServerCfg> FetchIceServers(const std::string &https_url, int timeout_sec) {
        std::vector<IceServerCfg> empty;
        bool is_tls = false;
        std::string host, path;
        uint16_t port = 443;
        if (!ParseIceUrl(https_url, is_tls, host, port, path)) {
            LOGE("[%s] bad url: %s", kTag, https_url.c_str());
            return empty;
        }

        SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
        if (!ctx) {
            LOGE("[%s] SSL_CTX_new failed", kTag);
            return empty;
        }
        // 显式加载 CA bundle（绕开 openssldir 泄漏）+ 默认路径兜底
        if (SSL_CTX_load_verify_locations(ctx, kCaBundle, nullptr) != 1) {
            LOGW("[%s] load %s failed, fallback default paths", kTag, kCaBundle);
        }
        SSL_CTX_set_default_verify_paths(ctx);
        SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);

        int fd = ConnectWithTimeout(host, port, timeout_sec);
        if (fd < 0) {
            LOGE("[%s] connect %s:%u failed/timeout", kTag, host.c_str(), port);
            SSL_CTX_free(ctx);
            return empty;
        }

        // 明文 HTTP 分支：ldrobot 等无 TLS 信令服务（/ice-servers 仅暴露 http）。
        // is_tls 为 true 时跳过本分支，走下方 TLS 逻辑。
        if (!is_tls) {
            std::string req = "GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\n"
                                                                             "User-Agent: remote_stream\r\nConnection: close\r\n\r\n";
            if (send(fd, req.data(), req.size(), 0) != static_cast<ssize_t>(req.size())) {
                LOGE("[%s] plain http send failed", kTag);
                close(fd);
                SSL_CTX_free(ctx);
                return empty;
            }
            std::string resp = ReadAllFd(fd);
            close(fd);
            SSL_CTX_free(ctx);
            std::string body = ExtractBody(resp);
            auto result = ParseIceServers(body);
            if (result.empty()) {
                LOGE("[%s] parse iceServers empty, body_len=%zu", kTag, body.size());
            } else {
                LOGI("[%s] got %zu ice servers (plain http)", kTag, result.size());
            }
            return result;
        }

        std::vector<IceServerCfg> result;
        SSL *ssl = SSL_new(ctx);
        if (!ssl) {
            close(fd);
            SSL_CTX_free(ctx);
            return empty;
        }
        SSL_set_tlsext_host_name(ssl, host.c_str()); // SNI（nginx 按域名分发证书）
        SSL_set_fd(ssl, fd);

        do {
            if (SSL_connect(ssl) != 1) {
                LOGE("[%s] TLS handshake failed (verify=%s)", kTag,
                     X509_verify_cert_error_string(SSL_get_verify_result(ssl)));
                break;
            }
            if (SSL_get_verify_result(ssl) != X509_V_OK) {
                LOGE("[%s] cert verify failed", kTag);
                break;
            }
            std::string req = "GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\n"
                                                                             "User-Agent: remote_stream\r\nConnection: close\r\n\r\n";
            if (SSL_write(ssl, req.data(), static_cast<int>(req.size())) !=
                static_cast<int>(req.size())) {
                LOGE("[%s] SSL_write failed", kTag);
                break;
            }
            std::string resp = ReadAll(ssl);
            std::string body = ExtractBody(resp);
            result = ParseIceServers(body);
            if (result.empty()) {
                LOGE("[%s] parse iceServers empty, body_len=%zu", kTag, body.size());
            } else {
                LOGI("[%s] got %zu ice servers", kTag, result.size());
            }
        } while (false);

        SSL_shutdown(ssl);
        SSL_free(ssl);
        close(fd);
        SSL_CTX_free(ctx);
        return result;
    }

} // namespace remote_stream
