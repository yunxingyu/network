#include "file_manager.h"

FileManager::FileManager(EU_ServiceType service_type, ServiceManager *service_manager_ptr) : ServiceBase(service_type, service_manager_ptr) 
{
    log_upload_ptr_ = std::make_shared<LogUpload>(service_manager_ptr_);
    ota_download_ptr_ = std::make_shared<OtaDownload>(service_manager_ptr_);
}

void FileManager::OnInit()
{
    log_upload_ptr_->OnInit();
    ota_download_ptr_->OnInit();
}
