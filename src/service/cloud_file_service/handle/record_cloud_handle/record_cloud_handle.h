#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "cloud_upload_inf.h"
#include "record_file_manager.h"
#include <set>

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif
class RecordCloudHandle
{
public:
    RecordCloudHandle();
    ~RecordCloudHandle(){
        stop_thread_ = true;
    }

    void OnInit();

    bool IsNeedUpload();

    void StartUploadThread();

    void StopUploadThread();

    bool IsThreadFinish()
    {
        return is_thread_finish_;
    }

    void SaveMowRecord(int mode);

    void DeleteMowRecord();

private:
    /** 
     * @brief: 上传日志线程
    */
    void UploadThread();

    int UploadRecord(std::string file_path);
    /**
     * @brief 上传数据
     * @param upload_param 
     * @param data 
     * @param len 
     * @return int 
     */
    int UploadDataToCloud(const std::string& upload_param, const std::string& file_name);

    bool IsOutTime(std::string time_str);
    
private:
    std::atomic<bool> stop_thread_          {true};
    std::atomic<bool> is_thread_finish_     {true};

    std::mutex map_mutex_;
    std::shared_ptr<RecordFileManager>  record_file_manager_ptr_ {nullptr};

    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
};
