#pragma once
/**
 * @file s3_sts_client.h
 * @author {zhoukanghua} (zhoukanghua@ldrobot.com)
 * @brief STS方式S3文件传输客户端，基于libcurl+OpenSSL实现AWS Signature V4签名
 * @version 0.3
 * @date 2026-05-18
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include <string>
#include <functional>
#include <mutex>
#include <atomic>
#include <memory>

namespace AwsS3 {

// STS凭证配置
struct StsConfig {
    std::string access_key_id;          // AWS访问密钥ID
    std::string secret_access_key;      // AWS秘密访问密钥
    std::string session_token;          // AWS会话令牌
    std::string region;                 // AWS区域
    std::string bucket;                 // S3桶名称
};

// 内部上下文，持有STS凭证
struct StsClientContext;

class S3StsClient {
public:
    S3StsClient();
    ~S3StsClient();

    /**
     * @brief 初始化S3客户端
     * @param config STS凭证配置
     * @return true成功 false失败
     */
    bool Init(const StsConfig& config);

    /**
     * @brief 反初始化，释放资源
     */
    void Deinit();

    /**
     * @brief 上传文件（从文件路径）
     * @param bucket 桶名称
     * @param key 对象键
     * @param file_path 本地文件路径
     * @param timeout 超时秒数，0为自动计算
     * @param call_back 进度回调（百分比0~99），可为空
     * @return 0成功 -1失败
     */
    int UploadFile(const std::string& bucket, const std::string& key,
                   const std::string& file_path, int timeout = 0,
                   std::function<void(int)> call_back = std::function<void(int)>());

    /**
     * @brief 上传文件（从内存数据）
     * @param bucket 桶名称
     * @param key 对象键
     * @param data 数据指针
     * @param len 数据长度
     * @param timeout 超时秒数，0为自动计算
     * @return 0成功 -1失败
     */
    int UploadData(const std::string& bucket, const std::string& key,
                   const char* data, long len, int timeout = 0);

    /**
     * @brief 下载文件
     * @param bucket 桶名称
     * @param key 对象键
     * @param file_path 本地保存路径
     * @param timeout 超时秒数
     * @param call_back 进度回调
     * @return 0成功 -1失败
     */
    int DownloadFile(const std::string& bucket, const std::string& key,
                     const std::string& file_path, int timeout = 0,
                     std::function<void(int)> call_back = std::function<void(int)>());

    /**
     * @brief 停止当前传输任务
     * @note 设置全局取消标志，所有由本实例发起的活跃传输都会在下一次进度回调时中止
     */
    void StopCurrentTask();

private:
    void DestroyContext();

    std::atomic<bool> cancel_flag_{false};  // 取消标志（原子，无需额外锁）
    std::mutex mutex_;                      // 仅保护 Init/Deinit 和 ctx_
    std::atomic<bool> initialized_{false};
    StsClientContext* ctx_ = nullptr;
};

} // namespace AwsS3
