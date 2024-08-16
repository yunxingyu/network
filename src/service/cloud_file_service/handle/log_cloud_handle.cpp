#include "log_cloud_handle.h"
#include <future>
#include <nlohmann/json.hpp>

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

LogCloudHandle::LogCloudHandle()
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
}

void LogCloudHandle::OnInit()
{
    
}

void LogCloudHandle::StartUploadThread()
{
    if (stop_thread_ && is_thread_finish_)
    {
        stop_thread_ = false;
        is_thread_finish_ = false;
        std::thread(&LogCloudHandle::UploadThread, this).detach();
    }
}

void LogCloudHandle::StopUploadThread()
{
    if (!stop_thread_)
    {
        stop_thread_ = true;
    }
}

void LogCloudHandle::UploadThread()
{
    while (stop_thread_)
    {
        if(upload_inf_ptr_ == nullptr){
            is_thread_finish_ = true;
            stop_thread_ = true;
            return;
        }
        bool upload_result; // 上传结果
        if(!upload_inf_ptr_->IsUploadFinished(upload_result)){
            std::this_thread::sleep_for(std::chrono::seconds(100));
            continue;
        }
        // 1. 获取日志文件
        // 2. 上传日志文件
        // 3. 删除日志文件
        std::string upload_param;

#if IOT_PLATFORM == AWS_IOT
        S3Protocol::UploadFileRequest upload_req = {"", "", "", ""};
        upload_param = nlohmann::json(upload_req).dump();
#endif  
        upload_inf_ptr_->StartUpload(upload_param);

        std::this_thread::sleep_for(std::chrono::seconds(100));
    }

    upload_inf_ptr_->StopUpload();
    is_thread_finish_ = true;
}
