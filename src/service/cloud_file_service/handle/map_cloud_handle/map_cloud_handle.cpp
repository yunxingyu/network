#include "map_cloud_handle.h"
#include "dev_param_info.h"
#include "date_time.h"
#include "path_util.h"
#include "file_utils.h"
#include "shm_navi_map.h"
#include "file_param_info.h"
#include "map_data.h"
#include "dev_shm.h"
#include "default_config.h"

MapCloudHandle::MapCloudHandle()
{
    map_data_upload_ptr_ = std::make_shared<MapDataUploadThread>();
    map_forbid_upload_ptr_ = std::make_shared<MapAreaUploadThread>();
}

void MapCloudHandle::OnInit()
{

}

void MapCloudHandle::StartUploadMapThread()
{
    map_data_upload_ptr_->StartUploadThread();
}

void MapCloudHandle::StartUploadMapAreaThread()
{
    map_forbid_upload_ptr_->StartUploadThread();
}

void MapCloudHandle::StartUploadMapRidAreaThread()
{
    map_forbid_upload_ptr_->StartUploadRidAreaThread();
}

void MapCloudHandle::StopUploadMapThread()
{
    map_data_upload_ptr_->StopUploadThread();
}

void MapCloudHandle::StopUploadMapAreaThread()
{
    map_forbid_upload_ptr_->StopUploadThread();
}

void MapCloudHandle::StopUploadMapRidAreaThread()
{
    map_forbid_upload_ptr_->StopUploadRidAreaThread();
}