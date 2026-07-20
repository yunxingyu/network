#include "map_area_upload_thread.h"
#include "path_util.h"
#include "dev_param_info.h"
#include "file_param_info.h"
#include "machine_info.h"
#include "date_time.h"
#include "file_utils.h"
#include "default_config.h"
#include "shm_path.h"
#include "remote_map_manager.h"
#include "time_uuid.h"
#include "platform_type.h"

MapAreaUploadThread::MapAreaUploadThread() : upload_inf_ptr_(std::make_shared<CloudUploadInf>())
{
}

void MapAreaUploadThread::OnInit()
{
    
}

void MapAreaUploadThread::StartUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    if(is_thread_finish_){
        is_thread_finish_ = false;
        stop_thread_ = false;
        std::thread(&MapAreaUploadThread::UploadThread, this).detach();
    }
}

void MapAreaUploadThread::StopUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;
}

void MapAreaUploadThread::UploadThread()
{
    LOGI("MapAreaUploadThread::UploadThread Start, cur_used_area_id:%s, has_uploaded_area_id:%s",
         FileParamInfo::cur_used_area_id().c_str(), FileParamInfo::has_uploaded_area_id().c_str());
    if (FileParamInfo::cur_used_area_id() == FileParamInfo::has_uploaded_area_id()) {
        LOGI("don't need upload area");
        return;
    }

    std::string upload_param;
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest map_data_upload_req; // 上传文件请求
        map_data_upload_req.category = "device";
        map_data_upload_req.sub_category = "map";
        map_data_upload_req.file_name = "map/map_manager_" + MachineInfo::dev_sn + ".tar.gz";
        map_data_upload_req.file_type = S3_FILE_TYPE_MAP;
        map_data_upload_req.auth_mode = S3Protocol::AUTH_MODE_STS;
        upload_param = nlohmann::json(map_data_upload_req).dump();
    }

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

        if (upload_inf_ptr_->StartUpload(upload_param, IOT_MAP_ZIP_FILE_DIR)) {
            LOGI("MapAreaUploadThread::UploadThread success.");
            FileParamInfo::sub_area_state = UPLOAD_SUCCESS;
            FileParamInfo::has_uploaded_area_id = FileParamInfo::cur_used_area_id();
            break;
        } else {
            LOGE("MapAreaUploadThread::UploadThread upload fail");
        }
        SleepMs(500);
    }

    is_thread_finish_ = true;
    LOGI("MapAreaUploadThread::UploadThread End"); 
}


bool MapAreaUploadThread::SaveDataToForbidFile()
{
    MowPath forbid_path_; // 获取禁止区域
    if (SHM_PATH->GetForbidPathPoint(forbid_path_) == false) {
        LOGE("GetForbidPathPoint fail\n");
        return false;
    }

    if (FileUtils::FileExist(REMOTE_FORBID_AREA) == false) {
        FileUtils::CreateEmptyFile(REMOTE_FORBID_AREA);
        std::string area_info_json = "{\"forbid_areas\":[]}";
        FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, area_info_json.c_str(), area_info_json.size());
    }

    nlohmann::json root_json;
    try{
        std::ifstream area_file(REMOTE_FORBID_AREA);
        area_file >> root_json;
        area_file.close();
    }catch (nlohmann::json::exception& e){
        LOGE("parse get remote forbid data error");
        root_json = {{"forbid_areas", nlohmann::json::array()}};
    }

    //获取id
    int max_id = 0;
    if(root_json.contains("forbid_areas")){
        nlohmann::json remote_forbid_json = root_json["forbid_areas"];
        if(remote_forbid_json.is_array()){
            int size = remote_forbid_json.size();
            if(size > 0){
                max_id = remote_forbid_json[size - 1]["id"].get<int>();
            }
        }
    }

    //载入禁区数据
    nlohmann::json vertex_json;
    for(auto& path_point: forbid_path_.path_points){
        nlohmann::json vertex_pos;
        vertex_pos.push_back(path_point.x);
        vertex_pos.push_back(path_point.y);

        vertex_json.push_back(vertex_pos);
    }

    nlohmann::json forbid_json;
    forbid_json["type"] = "remote_forbid";
    forbid_json["id"] = max_id + 1;
    forbid_json["vertexs"] = vertex_json;

    root_json["forbid_areas"].push_back(forbid_json);

    std::string buffer = root_json.dump();
    FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, buffer.c_str(), strlen(buffer.c_str()));

    return true;
}

void MapAreaUploadThread::ClearForbidFile()
{
    std::string area_info_json = "{\"forbid_areas\":[]}";
    if (FileUtils::FileExist(REMOTE_FORBID_AREA) == false) {
        FileUtils::CreateEmptyFile(REMOTE_FORBID_AREA);
        FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, area_info_json.c_str(), area_info_json.size());
    }else{
        FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, area_info_json.c_str(), area_info_json.size());
    }
}
