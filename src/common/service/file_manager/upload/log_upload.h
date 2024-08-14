#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "cloud_storage_platform.h"

class ServiceManager;

class LogUpload
{
public:
    LogUpload(ServiceManager *service_manager_ptr);
    ~LogUpload(){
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

    void UploadThread();

private:
    std::atomic<bool> stop_thread_          {false};
    std::atomic<bool> is_thread_finish_     {false};

    std::atomic<bool> is_upload_finish_     {false};
    std::atomic<bool> is_upload_success_    {false};
    std::mutex upload_mutex_;

    std::shared_ptr<CloudStoragePlatFormFactory> storage_factory_ptr_ {nullptr};
    std::shared_ptr<CloudStoragePlatFormInf> upload_obj_     {nullptr};

    ServiceManager *service_manager_ptr_;
};
