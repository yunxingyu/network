#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include <chrono>
#include <future>
#include "cloud_upload_inf.h"
#include "data_common.h"
#include "aws_s3_platform.h"

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

class DataPointCloudHandle
{
public:
    DataPointCloudHandle();
    ~DataPointCloudHandle();

    void OnInit();

    /**
     * @brief 启动数据点上传线程（异步上传）
     */
    void StartUploadThread();

    /**
     * @brief 停止数据点上传线程
     */
    void StopUploadThread();

    /**
     * @brief 检查上传线程是否已完成
     * @return true 线程已完成，false 线程正在运行
     */
    bool IsThreadRunning() { return thread_running_status_; }

    /**
     * @brief 上传数据点文件（同步方式，保留用于兼容）
     * @param file_path 数据点文件路径
     * @return true 上传成功，false 上传失败
     */
    bool UploadDataPoint(const std::string& file_path);

private:
    /**
     * @brief 上传线程函数
     */
    void UploadThread();

private:
    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
    std::shared_ptr<ModelCloudStorage> upload_obj_    {nullptr};
    std::atomic<bool> thread_running_status_          {false};
    std::mutex upload_mutex_;
    std::future<void> upload_future_;                  // 使用 future 管理线程，支持超时等待
};

