#pragma once
/**
 * @file s3_url_util.h
 * @brief S3 URL 解析工具函数（header-only，仅依赖标准库，便于单元测试）
 * @date 2026-07-09
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <string>

namespace S3UrlUtil {

/**
 * @brief 检测 URL 是否为 S3 presigned URL
 *
 * presigned URL 的 query string 中包含 X-Amz-Signature= 参数（由 AWS SDK 签发）。
 * 此类 URL 已自带签名，应直接 HTTP GET 下载，无需 STS 临时凭证重新签名。
 *
 * @param url 待检测的 URL
 * @return true 若 URL query 中含 X-Amz-Signature= 参数
 */
inline bool IsPresignedS3Url(const std::string& url) {
    return url.find("X-Amz-Signature=") != std::string::npos;
}

/**
 * @brief 从 path-style S3 URL 提取对象 key（去掉 host、bucket 名、query string）
 *
 * path-style URL 形如:
 *   https://s3.<region>.amazonaws.com[.cn]/<bucket>/<key>?<query>
 * 其中 path 第一段为 bucket 名，其后为对象 key。
 *
 * 示例:
 *   https://s3.cn-northwest-1.amazonaws.com.cn/mower-test/firmware/file.bin?X-Amz-Signature=...
 *     -> "firmware/file.bin"
 *
 * @param url path-style S3 URL
 * @return 对象 key；若 URL 无有效 key（空、只有 host、只有 bucket）则返回空字符串
 *
 * @note 仅处理 path-style URL；virtual-hosted-style URL（bucket 在 host 中）不在本函数处理范围。
 */
inline std::string ExtractS3KeyFromUrl(const std::string& url) {
    if (url.empty()) {
        return "";
    }
    // 跳过 scheme://，定位 host 起始
    size_t proto_end = url.find("://");
    size_t host_start = (proto_end == std::string::npos) ? 0 : proto_end + 3;
    // host 结束于第一个 '/'，其后为 path
    size_t path_start = url.find('/', host_start);
    if (path_start == std::string::npos) {
        return ""; // 只有 host，无 path
    }
    // path 截止到 query string（'?'）
    size_t query_pos = url.find('?', path_start);
    std::string path = (query_pos == std::string::npos)
        ? url.substr(path_start + 1)
        : url.substr(path_start + 1, query_pos - path_start - 1);
    if (path.empty()) {
        return "";
    }
    // path 第一段为 bucket 名，其后的内容才是对象 key
    size_t slash = path.find('/');
    if (slash == std::string::npos) {
        return ""; // 只有 bucket，无 key
    }
    return path.substr(slash + 1);
}

} // namespace S3UrlUtil
