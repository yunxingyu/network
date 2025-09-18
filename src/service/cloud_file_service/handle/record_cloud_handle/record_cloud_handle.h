#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "cloud_upload_inf.h"
#include "record_file_manager.h"
#include <set>
#include "data_common.h"
#include "aws_s3_platform.h"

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

    void SaveMowRecord(const ModMowRecordFb& mow_record_fb);

    void DeleteMowRecord();

private:
    /** 
     * @brief: 上传日志线程
    */
    void UploadThread();

    int UploadRecord(std::string file_path);

    bool IsOutTime(std::string time_str);
    
private:
    std::atomic<bool> stop_thread_          {true};
    std::atomic<bool> is_thread_finish_     {true};

    std::mutex map_mutex_;
    std::shared_ptr<RecordFileManager>  record_file_manager_ptr_ {nullptr};

    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};

    std::shared_ptr<ModelCloudStorage> upload_obj_     {nullptr};
};
