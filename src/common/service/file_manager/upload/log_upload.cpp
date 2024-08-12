#include "log_upload.h"
#include <future>
#include "iot_environment.h"
#include "service_manager.h"

LogUpload::LogUpload(ServiceManager *service_manager_ptr) : service_manager_ptr_(service_manager_ptr) 
{
    
}

void LogUpload::OnInit()
{
    storage_factory_ptr_ = service_manager_ptr_->getIotEnv()->GetIotCloudStorageFactoryPtr();
}

void LogUpload::StartUploadThread()
{
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if (stop_thread_ && is_thread_finish_)
    {
        stop_thread_ = false;
        is_thread_finish_ = false;
        std::thread(&LogUpload::UploadThread, this).detach();
    }
}

void LogUpload::StopUploadThread()
{
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if (!stop_thread_)
    {
        stop_thread_ = true;
    }
}

void LogUpload::UploadThread()
{
    while (stop_thread_)
    {
        // 1. 获取日志文件
        // 2. 上传日志文件
        // 3. 删除日志文件
        if(is_upload_finish_ && storage_factory_ptr_){
            is_upload_finish_ = false;
            upload_obj_ = storage_factory_ptr_->CreateObj();
            std::future<void> upload_future = std::async(std::launch::async, [this](const std::string& param){
                int iRet = upload_obj_->UploadFile(param);
                is_upload_success_ = iRet == 0 ? true : false;
                is_upload_finish_ = true;

            }, "param");
        }
        std::this_thread::sleep_for(std::chrono::seconds(100));
    }

    if(!is_upload_finish_){
        upload_obj_->Stop();
    }
    is_thread_finish_ = true; // 线程结束标志
}
