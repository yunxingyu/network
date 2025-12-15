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
#include "business_service.h"

MapCloudHandle::MapCloudHandle() : map_data_upload_ptr_(std::make_shared<MapDataUploadThread>()), 
                                   map_forbid_upload_ptr_(std::make_shared<MapAreaUploadThread>()) {}

void MapCloudHandle::OnInit()
{

}

void MapCloudHandle::StartUploadMapThread()
{
    // 地图上传开始时，停止静默升级下载
    auto ctrl_handle = BusinessService::Instance()->GetCtrlHandle();
    if (ctrl_handle != nullptr && ctrl_handle->IsDownloadingSilentOta()) {
        LOGW("Map upload started, stopping silent OTA download");
        ctrl_handle->StopSilentOtaDownload();
    }
    
    map_data_upload_ptr_->StartUploadThread();
}

void MapCloudHandle::StartUploadMapAreaThread()
{
    map_forbid_upload_ptr_->StartUploadThread();
}

void MapCloudHandle::StopUploadMapThread()
{
    map_data_upload_ptr_->StopUploadThread();
}

void MapCloudHandle::StopUploadMapAreaThread()
{
    map_forbid_upload_ptr_->StopUploadThread();
}
