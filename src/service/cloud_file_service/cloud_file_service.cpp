#include "cloud_file_service.h"

CloudFileService::CloudFileService()
{
    log_cloud_handle_ptr_ = std::make_shared<LogCloudHandle>();
}

void CloudFileService::OnInit()
{
    log_cloud_handle_ptr_->OnInit();
}

std::shared_ptr<LogCloudHandle> CloudFileService::GetLogCloudHandle()
{
    return log_cloud_handle_ptr_;
}