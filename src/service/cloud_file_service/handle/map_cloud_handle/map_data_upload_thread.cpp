#include "map_data_upload_thread.h"
#include "path_util.h"
#include "dev_param_info.h"
#include "machine_info.h"
#include "date_time.h"
#include "file_param_info.h"
#include "file_utils.h"
#include "shm_navi_map.h"
#include "map_data.h"
#include "remote_map_manager.h"
#include "dev_shm.h"
#include <filesystem>
#include "platform_type.h"
#include "map_status.h"
#include "default_config.h"

MapDataUploadThread::MapDataUploadThread() : upload_inf_ptr_(std::make_shared<CloudUploadInf>())
{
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

void MapDataUploadThread::UploadThread() {
    LOGI("MapDataUploadThread::UploadThread Start");

    bool is_need_upload_map = false;
    bool is_need_upload_plan = false;
    bool is_need_upload_backup_map = false;

    LOGI("cur_used_map_id:%s, has_uploaded_map_id:%s, cur_used_plan_id:%s, has_uploaded_plan_id:%s, cur_used_multi_map_md5:%s, has_uploaded_multi_map_md5:%s",
         FileParamInfo::cur_used_map_id().c_str(), FileParamInfo::has_uploaded_map_id().c_str(),
         FileParamInfo::cur_used_plan_id().c_str(), FileParamInfo::has_uploaded_plan_id().c_str(),
         MapStatus::cur_used_multi_map_md5().c_str(), MapStatus::has_uploaded_multi_map_md5().c_str());

    if (FileParamInfo::cur_used_map_id() != FileParamInfo::has_uploaded_map_id() && (!FileParamInfo::cur_used_map_id().empty())) {
        is_need_upload_map = true;
        has_uploading_map_id_ = FileParamInfo::cur_used_map_id();
    }

    if (FileParamInfo::cur_used_plan_id() != FileParamInfo::has_uploaded_plan_id() && (!FileParamInfo::cur_used_plan_id().empty())) {
        is_need_upload_plan = true;
        has_uploading_plan_id_ = FileParamInfo::cur_used_plan_id();
    }

    if (MapStatus::cur_used_multi_map_md5() != MapStatus::has_uploaded_multi_map_md5() && (!MapStatus::cur_used_multi_map_md5().empty())) {
        is_need_upload_backup_map = true;
    }

    std::string map_data_upload_param;

    if ((is_need_upload_map || is_need_upload_plan) && PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest map_data_upload_req; // 上传文件请求
        map_data_upload_req.category = "device";
        map_data_upload_req.sub_category = "map";
        map_data_upload_req.file_name = "map/map_manager_" + MachineInfo::dev_sn + ".tar.gz";
        map_data_upload_req.file_type = S3_FILE_TYPE_MAP;
        map_data_upload_req.auth_mode = S3Protocol::AUTH_MODE_STS;
        map_data_upload_param = nlohmann::json(map_data_upload_req).dump();
    }
    if (is_need_upload_backup_map && PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        // TODO:重启后/tmp/pack_map_tmp/没有备份地图，则需要重新打包地图，并上传
        bool is_file_exist = FileUtils::FileExist(MapStatus::multi_maps_info_file_path);
        if (is_file_exist == false) {
            MapStatus::multi_maps_info_file_name = "map_" + MachineInfo::dev_sn + "_0";
            MapStatus::multi_maps_info_file_path = std::string(MULTI_MAP_DIR) + MapStatus::multi_maps_info_file_name;
            if (FileUtils::FileExist(MapStatus::multi_maps_info_file_path) == false) {
                LOGW("multi_maps file not exist");
                is_thread_finish_ = true;
                return;
            }
        }

        S3Protocol::UploadFileRequest map_data_upload_req; // 上传文件请求
        map_data_upload_req.category = "device";
        map_data_upload_req.sub_category = "multi_maps";
        map_data_upload_req.file_name = "multi_maps/" + MapStatus::multi_maps_info_file_name;
        map_data_upload_req.file_type = S3_FILE_TYPE_MULTI_MAPS;
        map_data_upload_req.auth_mode = S3Protocol::AUTH_MODE_STS;
        map_data_upload_param = nlohmann::json(map_data_upload_req).dump();
    }

    // 上传地图
    if (is_need_upload_map || is_need_upload_plan) {
        while (!stop_thread_) {
            // 1.判断文件是否存在 2.判断文件大小是否大于0
            bool is_file_exist = FileUtils::FileExist(IOT_MAP_ZIP_FILE_DIR);
            int64_t file_size = 0;
            if (is_file_exist) {
                file_size = FileUtils::GetFileSize(IOT_MAP_ZIP_FILE_DIR);
            }
            if (is_file_exist == false || file_size <= 0) {
                LOGI("file not exist or size is 0, file_path[%s]", IOT_MAP_ZIP_FILE_DIR);
                SleepMs(2000);
                continue;
            }

            if (!upload_inf_ptr_->StartUpload(map_data_upload_param, IOT_MAP_ZIP_FILE_DIR)) {
                LOGE("upload map data is fail");
            } else {
                if (is_need_upload_plan) {
                    FileParamInfo::has_uploaded_plan_id = has_uploading_plan_id_;
                    FileParamInfo::sub_plan_state = UPLOAD_SUCCESS;
                }
                if (is_need_upload_map) {
                    FileParamInfo::has_uploaded_map_id = has_uploading_map_id_;
                    FileParamInfo::sub_map_state = UPLOAD_SUCCESS;
                }
                LOGD("MapDataUploadThread::UploadThread End, upload map data is success");
                break;
            }
            SleepMs(500);
        }
    } else if (is_need_upload_backup_map) {
        while (!stop_thread_) {
            // 1.判断文件是否存在 2.判断文件大小是否大于0
            bool is_file_exist = FileUtils::FileExist(MapStatus::multi_maps_info_file_path);
            int64_t file_size = 0;
            if (is_file_exist) {
                file_size = FileUtils::GetFileSize(MapStatus::multi_maps_info_file_path);
            }
            if (is_file_exist == false || file_size <= 0) {
                LOGI("file not exist or size is 0, file_path[%s]", MapStatus::multi_maps_info_file_path.c_str());
                SleepMs(2000);
                continue;
            }

            if (!upload_inf_ptr_->StartUpload(map_data_upload_param, MapStatus::multi_maps_info_file_path)) {
                LOGE("upload map data is fail");
            } else {
                MapStatus::has_uploaded_multi_map_md5 = MapStatus::cur_used_multi_map_md5();
                MapStatus::sub_multi_map_state = UPLOAD_SUCCESS;
                LOGD("MapDataUploadThread::UploadThread End, upload map data is success");
                break;
            }
            if (stop_thread_) {
                LOGI("MapDataUploadThread::UploadThread End, upload map data is fail, by other stop thread");
                is_thread_finish_ = true;
                return;
            }
            SleepMs(500);
        }
    }
    if (MapInfoIsChanged()) {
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