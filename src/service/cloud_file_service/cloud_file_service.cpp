#include "cloud_file_service.h"

CloudFileService::CloudFileService() : 
    log_cloud_handle_ptr_(std::make_shared<LogCloudHandle>()),
    map_cloud_handle_ptr_(std::make_shared<MapCloudHandle>()),
    record_cloud_handle_ptr_(std::make_shared<RecordCloudHandle>()),
    data_point_cloud_handle_ptr_(std::make_shared<DataPointCloudHandle>()) {
    LOGI("CloudFileService: log_cloud_handle_ptr_:%p, map_cloud_handle_ptr_:%p, record_cloud_handle_ptr_:%p, data_point_cloud_handle_ptr_:%p", 
        log_cloud_handle_ptr_.get(), map_cloud_handle_ptr_.get(), record_cloud_handle_ptr_.get(), data_point_cloud_handle_ptr_.get());
}

void CloudFileService::OnInit()
{
    log_cloud_handle_ptr_->OnInit();
    map_cloud_handle_ptr_->OnInit();
    record_cloud_handle_ptr_->OnInit();
    data_point_cloud_handle_ptr_->OnInit();
}

std::shared_ptr<LogCloudHandle> CloudFileService::GetLogCloudHandle()
{
    return log_cloud_handle_ptr_;
}

std::shared_ptr<MapCloudHandle> CloudFileService::GetMapCloudHandle()
{
    return map_cloud_handle_ptr_;
}

std::shared_ptr<RecordCloudHandle> CloudFileService::GetRecordCloudHandle()
{
    return record_cloud_handle_ptr_;
}

std::shared_ptr<DataPointCloudHandle> CloudFileService::GetDataPointCloudHandle()
{
    return data_point_cloud_handle_ptr_;
}