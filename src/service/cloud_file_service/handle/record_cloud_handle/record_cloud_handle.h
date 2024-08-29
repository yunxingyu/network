#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "cloud_upload_inf.h"

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif
class RecordCloudHandle
{
public:
    RecordCloudHandle();
    ~RecordCloudHandle(){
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

    std::string GetFinishReport()
    {
        return finish_report_time_;
    }

private:
    /** 
     * @brief: 上传日志线程
    */
    void UploadThread();

    /**
     * @brief 上传数据
     * @param upload_param 
     * @param data 
     * @param len 
     * @return int 
     */
    int UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len);

private:
    std::string uploaded_report_name_;
    std::string uploaded_map_name_;
    std::string uploaded_path_name_;

    std::string finish_report_time_;

    std::atomic<bool> stop_thread_          {false};
    std::atomic<bool> stop_write_thread_    {false};
    std::atomic<bool> is_thread_finish_     {false};

    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
};
