/**
 * @file device_sig.cpp
 * @brief 设备端凭证接口签名鉴权实现（LD-DEVICE-SIG-V1，OpenSSL EVP）。
 */

#include "device_sig.h"

#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rand.h>

#include "ld_log.h"

namespace remote_stream {

    namespace {

        constexpr int64_t kMinValidTimestamp = 1577836800; // 2020-01-01 UTC

        void SetErr(std::string *err, const std::string &msg) {
            if (err) *err = msg;
        }

        std::string OpenSslErr() {
            unsigned long e = ERR_get_error();
            if (e == 0) return "unknown";
            char buf[256];
            ERR_error_string_n(e, buf, sizeof(buf));
            return std::string(buf);
        }

        std::string HexLower(const unsigned char *data, size_t len) {
            static const char kHex[] = "0123456789abcdef";
            std::string s;
            s.resize(len * 2);
            for (size_t i = 0; i < len; ++i) {
                s[i * 2] = kHex[data[i] >> 4];
                s[i * 2 + 1] = kHex[data[i] & 0x0f];
            }
            return s;
        }

        std::string JsonEscape(const std::string &s) {
            std::string out;
            out.reserve(s.size() + 8);
            for (char c : s) {
                switch (c) {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default: out.push_back(c); break;
                }
            }
            return out;
        }

    } // namespace

    bool BuildDeviceSig(const std::string &key_path,
                        const std::string &sign_path,
                        const std::string &sn,
                        DeviceSigInfo *out, std::string *err) {
        if (!out) {
            SetErr(err, "out 为空");
            return false;
        }
        if (key_path.empty()) {
            SetErr(err, "设备私钥路径为空（device_key_path 未配置/未注入）");
            LOGE("[DeviceSig] %s", err ? err->c_str() : "key_path 为空");
            return false;
        }
        if (sign_path.empty() || sn.empty()) {
            SetErr(err, "sign_path 或 sn 为空");
            LOGE("[DeviceSig] sign_path/sn 为空");
            return false;
        }

        // 1. timestamp：Unix 秒，须与服务器偏差 <=300s（设备需已完成 NTP 校时）
        int64_t ts = static_cast<int64_t>(std::time(nullptr));
        if (ts < kMinValidTimestamp) {
            SetErr(err, "系统时间未同步 (ts=" + std::to_string(ts) + ")，需先 NTP 校时");
            LOGE("[DeviceSig] 系统时间未同步 ts=%lld，跳过请求（需先 NTP 校时）",
                 static_cast<long long>(ts));
            return false;
        }

        // 2. nonce：16 字节安全随机数 → 32 位小写 hex
        unsigned char nonce_raw[16];
        if (RAND_bytes(nonce_raw, static_cast<int>(sizeof(nonce_raw))) != 1) {
            SetErr(err, "RAND_bytes 失败: " + OpenSslErr());
            LOGE("[DeviceSig] RAND_bytes 失败: %s", OpenSslErr().c_str());
            return false;
        }
        std::string nonce = HexLower(nonce_raw, sizeof(nonce_raw));

        // 3. 待签串：5 行 \n 连接，最后一行后无换行
        std::string sign_str = "LD-DEVICE-SIG-V1\n";
        sign_str += sign_path;
        sign_str += "\n";
        sign_str += sn;
        sign_str += "\n";
        sign_str += std::to_string(ts);
        sign_str += "\n";
        sign_str += nonce;

        // 4. 加载设备证书私钥（与 AWS IoT MQTT 同一把 aws_mqtt.key）
        if (access(key_path.c_str(), R_OK) != 0) {
            SetErr(err, "设备私钥不可读: " + key_path + " (" + std::strerror(errno) + ")");
            LOGE("[DeviceSig] 设备私钥不可读: %s", key_path.c_str());
            return false;
        }
        BIO *bio = BIO_new_file(key_path.c_str(), "r");
        if (!bio) {
            SetErr(err, "打开私钥失败: " + key_path + " (" + OpenSslErr() + ")");
            LOGE("[DeviceSig] 打开私钥失败: %s", key_path.c_str());
            return false;
        }
        EVP_PKEY *pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
        BIO_free(bio);
        if (!pkey) {
            SetErr(err, "解析私钥失败: " + key_path + " (" + OpenSslErr() + ")");
            LOGE("[DeviceSig] 解析私钥失败: %s", key_path.c_str());
            return false;
        }

        // 5. SHA-256 签名：RSA 默认 PKCS#1 v1.5，EC 默认 DER 编码 ECDSA
        //    用 EVP_DigestSign 两段式（先 NULL 取长度再签）：OpenSSL 1.1.1 里
        //    EVP_DigestSignUpdate 是 `#define ... EVP_DigestUpdate` 宏、无导出符号，
        //    而 rk3576/mr527 实际链接的是 KVS 目录下的 OpenSSL 1.1.1 静态库
        //    （头文件来自 sysroot 3.x），用 Update/Final 组合会缺符号；EVP_DigestSign
        //    在 1.1.1 与 3.x 均有同名导出符号且语义一致。
        bool ok = false;
        EVP_MD_CTX *md_ctx = EVP_MD_CTX_new();
        std::vector<unsigned char> sig;
        size_t sig_len = 0;
        const unsigned char *tbs =
            reinterpret_cast<const unsigned char *>(sign_str.data());
        do {
            if (!md_ctx) {
                SetErr(err, "EVP_MD_CTX_new 失败");
                break;
            }
            if (EVP_DigestSignInit(md_ctx, nullptr, EVP_sha256(), nullptr, pkey) != 1) {
                SetErr(err, "EVP_DigestSignInit 失败: " + OpenSslErr());
                break;
            }
            if (EVP_DigestSign(md_ctx, nullptr, &sig_len, tbs, sign_str.size()) != 1 ||
                sig_len == 0) {
                SetErr(err, "EVP_DigestSign(size) 失败: " + OpenSslErr());
                break;
            }
            sig.resize(sig_len);
            if (EVP_DigestSign(md_ctx, sig.data(), &sig_len, tbs, sign_str.size()) != 1) {
                SetErr(err, "EVP_DigestSign 失败: " + OpenSslErr());
                break;
            }
            sig.resize(sig_len);
            ok = true;
        } while (false);
        if (md_ctx) EVP_MD_CTX_free(md_ctx);
        EVP_PKEY_free(pkey);
        if (!ok) {
            LOGE("[DeviceSig] 签名失败: %s", err ? err->c_str() : "unknown");
            return false;
        }

        // 6. 标准 Base64（含 = 填充，不换行）
        std::vector<unsigned char> b64(4 * ((sig.size() + 2) / 3) + 1);
        int b64_len = EVP_EncodeBlock(b64.data(), sig.data(), static_cast<int>(sig.size()));
        if (b64_len <= 0) {
            SetErr(err, "Base64 编码失败");
            LOGE("[DeviceSig] Base64 编码失败");
            return false;
        }

        out->timestamp = ts;
        out->nonce = nonce;
        out->signature.assign(reinterpret_cast<const char *>(b64.data()),
                              static_cast<size_t>(b64_len));
        return true;
    }

    bool BuildDeviceAuthBody(const std::string &key_path,
                             const std::string &sign_path,
                             const std::string &sn,
                             std::string *body_json, std::string *err) {
        if (!body_json) {
            SetErr(err, "body_json 为空");
            return false;
        }
        DeviceSigInfo sig;
        if (!BuildDeviceSig(key_path, sign_path, sn, &sig, err)) {
            return false;
        }
        // 仅 4 个字段：sn / timestamp(JSON 数字) / nonce / signature
        std::string body = "{\"sn\":\"" + JsonEscape(sn) +
                           "\",\"timestamp\":" + std::to_string(sig.timestamp) +
                           ",\"nonce\":\"" + sig.nonce +
                           "\",\"signature\":\"" + sig.signature + "\"}";
        *body_json = std::move(body);
        return true;
    }

} // namespace remote_stream
