#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "cloud_storage_platform.h"

class ServiceManager;

class OtaDownload
{
public:
    OtaDownload(ServiceManager *service_manager_ptr);
    ~OtaDownload(){}

    void OnInit();

    bool StartDownLoad(const std::string& ota_param);

    void StopDownLoad();

    bool isDownloadFinish(bool& is_download_result);

    void DownLoadProgress(int progress);
private:
    std::atomic<bool> is_download_success_  {false};
    std::atomic<bool> is_download_finish_   {false};
    std::mutex download_mutex_;

    std::shared_ptr<CloudStoragePlatFormFactory> storage_factory_ptr_ {nullptr};
    std::shared_ptr<CloudStoragePlatFormInf> download_obj_     {nullptr};

    ServiceManager *service_manager_ptr_;
};