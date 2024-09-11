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
    map_forbid_upload_ptr_ = std::make_shared<MapForbidUploadThread>();
}

void MapCloudHandle::OnInit()
{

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
