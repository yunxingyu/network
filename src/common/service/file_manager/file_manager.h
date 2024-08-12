#pragma once

#include "service_base.h"
#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <nlohmann/json.hpp>

#include "log_upload.h"
#include "ota_download.h"

class FileManager : public ServiceBase
{
public:
    FileManager(EU_ServiceType service_type, ServiceManager *service_manager_ptr);
    ~FileManager() {
    }

    virtual void OnInit() override;

    std::shared_ptr<LogUpload> GetLogUpload() {
        return log_upload_ptr_;
    }

    std::shared_ptr<OtaDownload> GetOtaDownload() {
        return ota_download_ptr_;
    }

private:
    std::shared_ptr<LogUpload> log_upload_ptr_  {nullptr};
    std::shared_ptr<OtaDownload> ota_download_ptr_  {nullptr};
};