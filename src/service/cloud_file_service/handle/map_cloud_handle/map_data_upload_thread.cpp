#include "map_data_upload_thread.h"
#include "path_util.h"
#include "dev_param_info.h"
#include "machine_info.h"
#include "dev_data_status.h"
#include "date_time.h"
#include "file_param_info.h"
#include "file_utils.h"
#include "shm_navi_map.h"
#include "map_data.h"
#include "remote_map_manager.h"
#include "dev_shm.h"
#include <filesystem>
#include "platform_type.h"

MapDataUploadThread::MapDataUploadThread() 
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
}

void MapDataUploadThread::OnInit()
{

}

void MapDataUploadThread::StartUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);

    if(is_thread_finish_){
        is_thread_finish_ = false;
        stop_thread_ = false;
        std::thread(&MapDataUploadThread::UploadThread, this).detach();
    }
}

void MapDataUploadThread::StopUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;
}

void MapDataUploadThread::UploadThread()
{
    LOGI("MapDataUploadThread::UploadThread Start");

    bool is_need_upload_map =  false;
    // bool is_need_upload_path = false;

    LOGI("cur_used_map_id:%s, has_uploaded_map_id:%s",   
         FileParamInfo::cur_used_map_id().c_str(), FileParamInfo::has_uploaded_map_id().c_str());

    if(FileParamInfo::cur_used_map_id() != FileParamInfo::has_uploaded_map_id() && (!FileParamInfo::cur_used_map_id().empty())){
        is_need_upload_map = true;
        has_uploading_map_id_ = FileParamInfo::cur_used_map_id();
    }
    
    std::string map_data_upload_param;

    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest map_data_upload_req; // 上传文件请求
        map_data_upload_req.category = "device";
        map_data_upload_req.sub_category = "map";
        map_data_upload_req.file_name = "map_manager_" + MachineInfo::dev_sn + ".tar.gz";
        map_data_upload_req.file_type = S3_FILE_TYPE_MAP;
        map_data_upload_param = nlohmann::json(map_data_upload_req).dump();

    }
    std::string str_path_data;
    std::vector<char> map_buffer;
    uint64_t map_buffer_len;
    if (RemoteMapManager::Instance()->GetPathAndMapInfo(str_path_data, map_buffer, map_buffer_len) == false) {
        LOGE("MapDataUploadThread::UploadThread End, get map data is fail");
        is_thread_finish_ = true;
        FileParamInfo::cur_used_map_id = "";
        FileParamInfo::has_uploaded_map_id = "";
        FileParamInfo::map_tar_time = "";
        return;
    }

    PathUtil::Instance()->ParseMapData();
    // 上传地图
    if(is_need_upload_map){

        while(!stop_thread_){
            if (upload_inf_ptr_->StartUpload(map_data_upload_param, IOT_MAP_ZIP_FILE_DIR) != 0) {
                LOGE("upload map data is fail");
            } else {
                uint64_t map_id = SHM_NAVIMAP->GetRemoteMapId();

                FileParamInfo::map_tar_time = std::to_string(map_id);
                FileParamInfo::has_uploaded_map_id = has_uploading_map_id_;
                FileParamInfo::sub_map_state = UPLOAD_SUCCESS;
                LOGD("MapDataUploadThread::UploadThread End, upload map data is success");
                break;
            }
            if (stop_thread_) {
                LOGI("MapDataUploadThread::UploadThread End, upload map data is fail, by other stop thread");
                is_thread_finish_ = true;
                return;
            }
            SleepMs(10000);
        }
    }
    if(MapInfoIsChanged()){
        LOGD("MapDataUploadThread::UploadDataToCloud has change, stop upload");
        is_thread_finish_ = true;
        return;
    }
    
    is_thread_finish_ = true;
    LOGI("MapDataUploadThread::UploadThread End");
}

bool MapDataUploadThread::MapInfoIsChanged()
{
    if(FileParamInfo::cur_used_map_id() != has_uploading_map_id_){
        return true;
    }
    return false;
}