#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "iot_cloud_storage.h"

class ServiceManager;

class OtaDownload
{
public:
    OtaDownload(ServiceManager *service_manager_ptr);
    ~OtaDownload(){}

    void OnInit();

    bool StartDownLoad();

    void StopDownLoad();

    bool isDownloadFinish(bool& is_download_result);

private:
    std::atomic<bool> is_download_success_  {false};
    std::atomic<bool> is_download_finish_   {false};
    std::mutex download_mutex_;

    std::shared_ptr<IotCloudStorageFactory> storage_factory_ptr_ {nullptr};
    std::shared_ptr<IotCloudStorageInf> download_obj_     {nullptr};

    ServiceManager *service_manager_ptr_;
};