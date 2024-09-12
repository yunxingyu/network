#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "cloud_upload_inf.h"
#include "log_writer.h"
#include "closed_data_writer.h"

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif
class LogCloudHandle
{
public:
    LogCloudHandle();
    ~LogCloudHandle(){
        std::lock_guard<std::mutex> lock(log_mutex_);
        stop_write_thread_ = true;
        stop_thread_ = true;
    }

    void OnInit();

    void StartUploadThread();

    void StopUploadThread();

    bool IsThreadFinish()
    {
        return is_thread_finish_;
    }

private:
    /** 
     * @brief: 上传日志线程
    */
    void UploadThread();

    void WriteThread();

    /**
     * @brief : 上传日志,算法闭合数据，单次调用所有文件
     */
    void SendAllFile(int file_type, const std::string& root_dir);

    /**
     * @brief 上传DRC数据，单次调用上传一个文件
     */
    void SendOneFile(const std::string& root_dir);

    int UploadDataToCloud(const std::string& upload_param, const std::string& file_path);

    bool GetUploadLogInfo(int file_type, const std::string& root_dir, const std::string& filename, S3Protocol::UploadFileRequest& upload_request, std::string& err_msg);

private:
    std::atomic<bool> stop_thread_          {true};
    std::atomic<bool> stop_write_thread_    {false};
    std::atomic<bool> is_thread_finish_     {true};

    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
    std::shared_ptr<LogWriter> log_writer_ptr_      {nullptr};
    std::shared_ptr<ClosedDataWriter> closed_data_writer_ptr_ {nullptr};
    std::mutex log_mutex_;
};
