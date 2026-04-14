#pragma once
#include "cloud_upload_inf.h"
#include "event_bus.h"
#include <string>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <atomic>
#include <filesystem>

namespace fs = std::filesystem;

class LidarDataCollectionCloudHandle {
public:
    static LidarDataCollectionCloudHandle& GetInstance();

    // 禁止拷贝和赋值
    LidarDataCollectionCloudHandle(const LidarDataCollectionCloudHandle&) = delete;
    LidarDataCollectionCloudHandle& operator=(const LidarDataCollectionCloudHandle&) = delete;

    // 主处理函数（由事件回调调用）
    void HandleLidarDataCollection(const std::string& system_version,const std::string& base_dir);

private:
    LidarDataCollectionCloudHandle();
    ~LidarDataCollectionCloudHandle();

    // 上传循环（在独立线程中运行）
    void UploadLoop();

    // 尝试上传单个文件
    bool TryUploadLidarFile(const std::string& local_path,
                            const std::string& remote_name,
                            const std::string& system_version,
                            struct tm* t);

    // 扫描并上传所有待上传文件（.zip.gz）
    void UploadAllPendingFiles(const std::string& dir_path,
                               const std::string& system_version);

    // 通知上传线程有新的文件需要上传
    void NotifyNewFile(const std::string& system_version,const std::string& base_dir);

    // 成员变量
    std::mutex mtx_;
    std::condition_variable cv_;
    std::atomic<bool> stop_;
    bool pending_;                     // 有待上传文件标志（受mtx_保护）
    std::thread upload_thread_;

    std::string system_version_;
    std::string base_dir_;
    static constexpr int MAX_FILE_RETENTION_DAYS = 7;  // 文件最大保留天数
};