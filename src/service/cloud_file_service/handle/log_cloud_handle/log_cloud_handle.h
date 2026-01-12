#pragma once

#include "cloud_upload_inf.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

class LogCloudHandle {
public:
    LogCloudHandle();
    ~LogCloudHandle() {
        std::lock_guard<std::mutex> lock(log_mutex_);
        thread_status_ = true;
    }

    void OnInit();

    void StartUploadThread();

    void StopUploadThread();

    bool IsThreadRunning() { return thread_status_; }

private:
    void UploadThread();

    /**
     * @brief 日志上传
     * @param file_type 日志类型 0[文本] 1[图像] 2[drc]
     * @param root_dir
     */
    // void SendAllFile(int file_type, const std::string &root_dir);
    void SendAllFile(int file_type);

    /**
     * @brief 上传DRC数据，单次调用上传一个文件
     */
    void SendOneFile(int file_type);

    /**
     * @brief 上传备份DRC数据
     * 
     * @param file_type 
     */
    void SendBackupOneFile(int file_type);

    int UploadDataToCloud(const std::string &upload_param, const std::string &file_path);

    bool GetUploadLogInfo(int file_type, const std::string &root_dir, const std::string &filename, S3Protocol::UploadFileRequest &upload_request, std::string &err_msg);

private:
    std::atomic<bool> thread_status_                    {false};
    std::shared_ptr<CloudUploadInf> upload_inf_ptr_     {nullptr};

    std::mutex log_mutex_;
};
