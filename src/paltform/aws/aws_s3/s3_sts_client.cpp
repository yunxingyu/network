#include "s3_sts_client.h"
#include "ld_log.h"
#include "http_transfer.h"

#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/sha.h>

#include <cstring>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>

namespace AwsS3 {

// ========== STS凭证上下文 ==========

struct StsClientContext {
    std::string region;
    std::string access_key_id;
    std::string secret_access_key;
    std::string session_token;
    std::string bucket;
};

// ========== 加密辅助函数 ==========

static std::string to_hex(const unsigned char* data, size_t len) {
    static const char hex_chars[] = "0123456789abcdef";
    std::string result;
    result.reserve(len * 2);
    for (size_t i = 0; i < len; i++) {
        result.push_back(hex_chars[(data[i] >> 4) & 0x0f]);
        result.push_back(hex_chars[data[i] & 0x0f]);
    }
    return result;
}

static std::string sha256_hash(const std::string& data) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(data.data()), data.size(), hash);
    return to_hex(hash, SHA256_DIGEST_LENGTH);
}

static std::string sha256_hash(const unsigned char* data, size_t len) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(data, len, hash);
    return to_hex(hash, SHA256_DIGEST_LENGTH);
}

static std::vector<unsigned char> hmac_sha256_raw(const std::string& key, const std::string& data) {
    unsigned char result[EVP_MAX_MD_SIZE];
    unsigned int result_len = 0;
    HMAC(EVP_sha256(), key.data(), static_cast<int>(key.size()),
         reinterpret_cast<const unsigned char*>(data.data()), data.size(),
         result, &result_len);
    return std::vector<unsigned char>(result, result + result_len);
}

static std::vector<unsigned char> hmac_sha256_raw(const std::vector<unsigned char>& key, const std::string& data) {
    unsigned char result[EVP_MAX_MD_SIZE];
    unsigned int result_len = 0;
    HMAC(EVP_sha256(), key.data(), static_cast<int>(key.size()),
         reinterpret_cast<const unsigned char*>(data.data()), data.size(),
         result, &result_len);
    return std::vector<unsigned char>(result, result + result_len);
}

// ========== AWS Signature V4 ==========

static void get_utc_timestamps(std::string& amz_date, std::string& date_stamp) {
    time_t now = time(nullptr);
    struct tm tm_buf;
    gmtime_r(&now, &tm_buf);

    char date_str[32];
    strftime(date_str, sizeof(date_str), "%Y%m%dT%H%M%SZ", &tm_buf);
    amz_date = date_str;

    char stamp_str[16];
    strftime(stamp_str, sizeof(stamp_str), "%Y%m%d", &tm_buf);
    date_stamp = stamp_str;
}

struct AwsSignResult {
    std::string authorization;
    std::string amz_date;
    std::string content_sha256;
};

/**
 * @brief AWS Signature Version 4 签名计算
 * @param method        HTTP方法: "PUT" / "GET"
 * @param host          S3主机名, 如 "bucket.s3.cn-north-1.amazonaws.com.cn"
 * @param canonical_path S3对象路径, 如 "/MGS02/device/{sn}/data_point_collection.json"
 * @param region        AWS区域, 如 "cn-north-1"
 * @param access_key    AWS临时访问密钥ID (来自STS ARN响应)
 * @param secret_key    AWS临时秘密访问密钥 (来自STS ARN响应)
 * @param session_token AWS会话令牌 (来自STS ARN响应, STS方式必需)
 * @param payload_hash  请求体SHA256哈希值:
 *                      - 上传文件/下载时用 "UNSIGNED-PAYLOAD"
 *                      - 上传内存数据时计算实际数据的sha256_hash()
 * @return AwsSignResult 包含Authorization头、amz-date、content-sha256
 *
 * 签名流程 (AWS官方规范):
 *   1. 构建Canonical Request
 *      = method + "\n" + path + "\n" + "" + "\n"
 *        + canonical_headers + "\n" + signed_headers + "\n" + payload_hash
 *   2. 构建String to Sign
 *      = "AWS4-HMAC-SHA256\n" + amz_date + "\n" + credential_scope + "\n" + sha256(canonical_request)
 *   3. 派生Signing Key (4层HMAC链):
 *      k_date = HMAC("AWS4" + secret_key, date_stamp)
 *      k_region = HMAC(k_date, region)
 *      k_service = HMAC(k_region, "s3")
 *      k_signing = HMAC(k_service, "aws4_request")
 *   4. 计算Signature = HMAC(k_signing, string_to_sign) 转16进制
 *   5. 组装Authorization Header
 */
static AwsSignResult sign_request_v4(
    const std::string& method,
    const std::string& host,
    const std::string& canonical_path,
    const std::string& region,
    const std::string& access_key,
    const std::string& secret_key,
    const std::string& session_token,
    const std::string& payload_hash)
{
    AwsSignResult result;
    result.content_sha256 = payload_hash;

    std::string amz_date, date_stamp;
    get_utc_timestamps(amz_date, date_stamp);
    result.amz_date = amz_date;

    // Canonical headers (must be sorted by header name)
    std::string canonical_headers =
        "host:" + host + "\n" +
        "x-amz-content-sha256:" + payload_hash + "\n" +
        "x-amz-date:" + amz_date + "\n";

    std::string signed_headers = "host;x-amz-content-sha256;x-amz-date";

    if (!session_token.empty()) {
        canonical_headers += "x-amz-security-token:" + session_token + "\n";
        signed_headers += ";x-amz-security-token";
    }

    // Canonical request
    std::string canonical_request =
        method + "\n" +
        canonical_path + "\n" +
        "\n" +                           // query string (empty)
        canonical_headers + "\n" +
        signed_headers + "\n" +
        payload_hash;

    // Credential scope
    std::string credential_scope = date_stamp + "/" + region + "/s3/aws4_request";

    // String to sign
    std::string string_to_sign =
        "AWS4-HMAC-SHA256\n" +
        amz_date + "\n" +
        credential_scope + "\n" +
        sha256_hash(canonical_request);

    // Signing key: HMAC chain
    std::string k_start = "AWS4" + secret_key;
    auto k_date     = hmac_sha256_raw(k_start,    date_stamp);
    auto k_region   = hmac_sha256_raw(k_date,     region);
    auto k_service  = hmac_sha256_raw(k_region,   "s3");
    auto k_signing  = hmac_sha256_raw(k_service,  "aws4_request");

    // Signature
    auto sig_bytes = hmac_sha256_raw(k_signing, string_to_sign);
    std::string signature = to_hex(sig_bytes.data(), sig_bytes.size());

    // Authorization header value
    result.authorization =
        "AWS4-HMAC-SHA256 Credential=" + access_key + "/" + credential_scope +
        ", SignedHeaders=" + signed_headers +
        ", Signature=" + signature;

    return result;
}

// ========== URL / Host 构建 ==========

static std::string build_s3_host(const std::string& bucket, const std::string& region) {
    if (region.find("cn-") == 0) {
        return bucket + ".s3." + region + ".amazonaws.com.cn";
    }
    return bucket + ".s3." + region + ".amazonaws.com";
}

static std::string build_s3_url(const std::string& bucket, const std::string& region,
                                 const std::string& path) {
    return "https://" + build_s3_host(bucket, region) + path;
}

// ========== S3StsClient 生命周期 ==========

S3StsClient::S3StsClient() {}

S3StsClient::~S3StsClient() {
    Deinit();
}

void S3StsClient::DestroyContext() {
    delete ctx_;
    ctx_ = nullptr;
}

void S3StsClient::Deinit() {
    std::lock_guard<std::mutex> lock(mutex_);
    DestroyContext();
    initialized_ = false;
}

bool S3StsClient::Init(const StsConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (initialized_) {
        return true;
    }
    DestroyContext();

    ctx_ = new StsClientContext();
    ctx_->region            = config.region;
    ctx_->access_key_id     = config.access_key_id;
    ctx_->secret_access_key = config.secret_access_key;
    ctx_->session_token     = config.session_token;
    ctx_->bucket            = config.bucket;

    initialized_ = true;
    LOGI("S3StsClient: init success (libcurl), region=%s, bucket=%s",
         config.region.c_str(), config.bucket.c_str());
    return true;
}

// ========== 上传文件（从文件路径） ==========

int S3StsClient::UploadFile(const std::string& bucket, const std::string& key,
                             const std::string& file_path, int timeout,
                             std::function<void(int)> call_back) {
    if (!initialized_ || !ctx_) {
        LOGE("S3StsClient::UploadFile: not initialized");
        return -1;
    }

    // AWS Signature V4 签名
    std::string canonical_path = "/" + key;
    std::string host = build_s3_host(bucket, ctx_->region);
    std::string url  = build_s3_url(bucket, ctx_->region, canonical_path);

    auto sign = sign_request_v4("PUT", host, canonical_path, ctx_->region,
                                ctx_->access_key_id, ctx_->secret_access_key,
                                ctx_->session_token, "UNSIGNED-PAYLOAD");

    // 重置取消标志
    cancel_flag_.store(false, std::memory_order_relaxed);

    // 构建请求头
    std::vector<std::string> headers;
    headers.push_back("Authorization: " + sign.authorization);
    headers.push_back("x-amz-date: " + sign.amz_date);
    headers.push_back("x-amz-content-sha256: " + sign.content_sha256);
    headers.push_back("Content-Type: application/octet-stream");
    if (!ctx_->session_token.empty()) {
        headers.push_back("x-amz-security-token: " + ctx_->session_token);
    }

    Net::TransferConfig config;
    config.url = std::move(url);
    config.headers = std::move(headers);
    config.timeout_sec = timeout > 0 ? timeout : 300;
    config.connect_timeout_sec = 30;

    // 进度回调适配：字节数 -> 百分比
    Net::ProgressCallback progress_adapter;
    if (call_back) {
        progress_adapter = [call_back](int64_t total, int64_t now) {
            if (total > 0) {
                int percent = static_cast<int>(now * 100 / total);
                if (percent > 99) percent = 99;
                call_back(percent);
            }
        };
    }

    std::string response_body;
    int ret = Net::HttpPutFile(config, file_path, &response_body, &cancel_flag_, std::move(progress_adapter));

    if (ret != 0) {
        LOGE("S3StsClient::UploadFile: failed, key=%s, response=%s",
             key.c_str(), response_body.empty() ? "(empty)" : response_body.c_str());
    } else {
        LOGI("S3StsClient::UploadFile: success, key=%s", key.c_str());
    }
    return ret;
}

// ========== 上传文件（从内存数据） ==========

int S3StsClient::UploadData(const std::string& bucket, const std::string& key,
                             const char* data, long len, int timeout) {
    if (!initialized_ || !ctx_) {
        LOGE("S3StsClient::UploadData: not initialized");
        return -1;
    }

    // 计算数据 SHA256 用于签名
    std::string payload_hash = sha256_hash(reinterpret_cast<const unsigned char*>(data),
                                            static_cast<size_t>(len));

    // AWS Signature V4 签名
    std::string canonical_path = "/" + key;
    std::string host = build_s3_host(bucket, ctx_->region);
    std::string url  = build_s3_url(bucket, ctx_->region, canonical_path);

    auto sign = sign_request_v4("PUT", host, canonical_path, ctx_->region,
                                ctx_->access_key_id, ctx_->secret_access_key,
                                ctx_->session_token, payload_hash);

    // 重置取消标志
    cancel_flag_.store(false, std::memory_order_relaxed);

    // 构建请求头
    std::vector<std::string> headers;
    headers.push_back("Authorization: " + sign.authorization);
    headers.push_back("x-amz-date: " + sign.amz_date);
    headers.push_back("x-amz-content-sha256: " + sign.content_sha256);
    headers.push_back("Content-Type: application/octet-stream");
    if (!ctx_->session_token.empty()) {
        headers.push_back("x-amz-security-token: " + ctx_->session_token);
    }

    Net::TransferConfig config;
    config.url = std::move(url);
    config.headers = std::move(headers);
    config.timeout_sec = timeout > 0 ? timeout : 300;
    config.connect_timeout_sec = 30;

    std::string response_body;
    int ret = Net::HttpPutData(config, data, static_cast<size_t>(len), &response_body, &cancel_flag_);

    if (ret != 0) {
        LOGE("S3StsClient::UploadData: failed, key=%s, response=%s",
             key.c_str(), response_body.empty() ? "(empty)" : response_body.c_str());
    } else {
        LOGI("S3StsClient::UploadData: success, key=%s", key.c_str());
    }
    return ret;
}

// ========== 下载文件 ==========

int S3StsClient::DownloadFile(const std::string& bucket, const std::string& key,
                               const std::string& file_path, int timeout,
                               std::function<void(int)> call_back) {
    if (!initialized_ || !ctx_) {
        LOGE("S3StsClient::DownloadFile: not initialized");
        return -1;
    }

    // AWS Signature V4 签名
    std::string canonical_path = "/" + key;
    std::string host = build_s3_host(bucket, ctx_->region);
    std::string url  = build_s3_url(bucket, ctx_->region, canonical_path);

    auto sign = sign_request_v4("GET", host, canonical_path, ctx_->region,
                                ctx_->access_key_id, ctx_->secret_access_key,
                                ctx_->session_token, "UNSIGNED-PAYLOAD");

    // 重置取消标志
    cancel_flag_.store(false, std::memory_order_relaxed);

    // 构建请求头
    std::vector<std::string> headers;
    headers.push_back("Authorization: " + sign.authorization);
    headers.push_back("x-amz-date: " + sign.amz_date);
    headers.push_back("x-amz-content-sha256: " + sign.content_sha256);
    if (!ctx_->session_token.empty()) {
        headers.push_back("x-amz-security-token: " + ctx_->session_token);
    }

    Net::TransferConfig config;
    config.url = std::move(url);
    config.headers = std::move(headers);
    config.timeout_sec = timeout > 0 ? timeout : 300;
    config.connect_timeout_sec = 30;
    config.enable_resume = true; // OTA 固件包较大，启用断点续传避免弱网下从头重下

    // 进度回调适配：字节数 -> 百分比
    Net::ProgressCallback progress_adapter;
    if (call_back) {
        progress_adapter = [call_back](int64_t total, int64_t now) {
            if (total > 0) {
                int percent = static_cast<int>(now * 100 / total);
                if (percent > 99) percent = 99;
                call_back(percent);
            }
        };
    }

    int ret = Net::HttpGetFile(config, file_path, &cancel_flag_, std::move(progress_adapter));

    if (ret != 0) {
        LOGE("S3StsClient::DownloadFile: failed, key=%s", key.c_str());
    } else {
        LOGI("S3StsClient::DownloadFile: success, key=%s -> %s", key.c_str(), file_path.c_str());
    }
    return ret;
}

// ========== 取消当前任务 ==========

void S3StsClient::StopCurrentTask() {
    cancel_flag_.store(true, std::memory_order_relaxed);
    LOGW("S3StsClient::StopCurrentTask: cancel flag set");
}

} // namespace AwsS3
