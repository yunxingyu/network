#include "map_cloud_handle.h"
#include "dev_param_info.h"
#include "date_time.h"
#include "path_util.h"

MapCloudHandle::MapCloudHandle()
{
    map_data_upload_ptr_ = std::make_shared<MapDataUploadThread>();
    map_forbid_upload_ptr_ = std::make_shared<MapForbidUploadThread>();
}

void MapCloudHandle::OnInit()
{
    map_data_upload_ptr_->OnInit();
}

void MapCloudHandle::StartUploadMapThread()
{
    map_data_upload_ptr_->StartUploadThread();
}

void MapCloudHandle::StartUploadForbidThread()
{
    map_forbid_upload_ptr_->StartUploadThread();
}

void MapCloudHandle::StopUploadMapThread()
{
    map_data_upload_ptr_->StopUploadThread();
}

void MapCloudHandle::StopUploadForbidThread()
{
    map_forbid_upload_ptr_->StopUploadThread();
}

void MapCloudHandle::SaveForbidData()
{
    map_forbid_upload_ptr_->SaveForbidData();
}

void MapCloudHandle::SaveMapData()
{
    map_data_upload_ptr_->SaveMapData();
}

void MapCloudHandle::DeleteMap()
{
    map_data_upload_ptr_->DeleteMapData();
    map_forbid_upload_ptr_->DeleteForbidData();
}
