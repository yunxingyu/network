#pragma once

/**
 * @file http_transfer.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 通用 HTTP 传输接口
 * @version 0.1
 * @date 2026-05-18
 * 
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 * 
 */

#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <cstdint>
#include <cstddef>

namespace Net {

/**
 * @brief HTTP 传输配置（线程安全：每个请求独立使用）
 */
struct TransferConfig {
    std::string url;                       // 请求 URL
    std::vector<std::string> headers;      // 请求头列表
    std::string ca_info = "/etc/ssl/certs/ca-certificates.crt"; // CA 证书路径
    long timeout_sec = 300;                // 总超时（秒）
    long connect_timeout_sec = 30;         // 连接超时（秒）
    bool verify_ssl = true;                // 是否校验 SSL
    bool enable_resume = false;            // 是否启用断点续传（GET 下载时从已下载位置续传）
};

/**
 * @brief 进度回调
 * @param total 总字节数（可能为 0 表示未知）
 * @param now   已传输字节数
 */
using ProgressCallback = std::function<void(int64_t total, int64_t now)>;

/**
 * @brief HTTP PUT 上传（内存数据）
 * @param config      传输配置
 * @param data        数据指针
 * @param len         数据长度
 * @param response    响应体输出（可为 nullptr）
 * @param cancel_flag 取消标志指针（可为 nullptr）
 * @param progress    进度回调（可为 nullptr）
 * @return 0 成功，-1 失败
 *
 * @note 线程安全：多个线程可同时调用，各自独立创建 CURL handle
 */
int HttpPutData(const TransferConfig& config,
                const char* data, size_t len,
                std::string* response = nullptr,
                std::atomic<bool>* cancel_flag = nullptr,
                ProgressCallback progress = nullptr);

/**
 * @brief HTTP PUT 上传（文件）
 * @param config      传输配置
 * @param file_path   本地文件路径
 * @param response    响应体输出（可为 nullptr）
 * @param cancel_flag 取消标志指针（可为 nullptr）
 * @param progress    进度回调（可为 nullptr）
 * @return 0 成功，-1 失败
 */
int HttpPutFile(const TransferConfig& config,
                const std::string& file_path,
                std::string* response = nullptr,
                std::atomic<bool>* cancel_flag = nullptr,
                ProgressCallback progress = nullptr);

/**
 * @brief HTTP GET 下载到文件
 * @param config      传输配置
 * @param file_path   本地保存路径（覆盖写）
 * @param cancel_flag 取消标志指针（可为 nullptr）
 * @param progress    进度回调（可为 nullptr）
 * @return 0 成功，-1 失败
 *
 * @note 下载失败时会自动删除已写入的不完整文件
 */
int HttpGetFile(const TransferConfig& config,
                const std::string& file_path,
                std::atomic<bool>* cancel_flag = nullptr,
                ProgressCallback progress = nullptr);

} // namespace Net
