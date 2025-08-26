#include "map_area_upload_thread.h"
#include "path_util.h"
#include "dev_param_info.h"
#include "file_param_info.h"
#include "machine_info.h"
#include "dev_data_status.h"
#include "date_time.h"
#include "file_utils.h"
#include "default_config.h"
#include "shm_path.h"
#include "remote_map_manager.h"
#include "time_uuid.h"
#include "platform_type.h"

MapAreaUploadThread::MapAreaUploadThread() 
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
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
    LOGI("MapAreaUploadThread::UploadThread Start");
    has_uploading_area_time_ = FileParamInfo::cur_used_area_id();

    std::string upload_param;
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_req; // 上传文件请求
        upload_req.category = "device";
        upload_req.sub_category = "area";
        upload_req.file_name = "area_" + MachineInfo::dev_sn+".txt";
        upload_req.file_type = S3_FILE_TYPE_AREA;
        upload_param = nlohmann::json(upload_req).dump();
    }

    // 获取数据
    std::string str_forbid_info;
    RemoteMapManager::Instance()->GetMapAllAreaInfo(str_forbid_info);

    if(str_forbid_info.empty()){
        LOGE("MapAreaUploadThread::UploadThread GetForbidInfo fail");
        is_thread_finish_ = true;
        FileParamInfo::cur_used_area_id = "";
        FileParamInfo::has_uploaded_area_id = "";
        FileParamInfo::area_time = "";
        return;
    }
    // 上传直到成功，或者被外界中断
    while(!stop_thread_){
        // 上传数据
        if(upload_inf_ptr_->StartUpload(upload_param, str_forbid_info.c_str(), str_forbid_info.length()) == 0){
            //FileParamInfo::area_time = has_uploading_area_time_;
            //FileParamInfo::has_uploaded_area_id = has_uploading_area_time_;
            LOGI("MapAreaUploadThread::UploadThread success. update area_time ... "); 
            FileParamInfo::need_upload_area = false; 
            FileParamInfo::area_time =  FileParamInfo::has_uploaded_area_id = TimeUUID::generateUUID();
            break;
        }else{
            LOGE("MapAreaUploadThread::UploadThread upload fail");
        }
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
    }catch (nlohmann::json::parse_error& e){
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

void MapAreaUploadThread::StartUploadRidAreaThread() {
    std::lock_guard<std::mutex> lock(map_mutex_);
    if (is_rid_uploading_ == false) {
        LOGI("MapAreaUploadThread::StartUploadRidAreaThread()");
        is_rid_uploading_ = true;
        std::thread(&MapAreaUploadThread::UploadRidAreaThread, this).detach();
    }
}

void MapAreaUploadThread::StopUploadRidAreaThread() {
    LOGI("MapAreaUploadThread::StopUploadRidAreaThread()");

    std::lock_guard<std::mutex> lock(map_mutex_);
    is_rid_uploading_ = false;
}

void MapAreaUploadThread::UploadRidAreaThread() {
    LOGI("MapAreaUploadThread::UploadRidAreaThread Start");

    std::string upload_param;
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
    upload_req.category = "device";
    upload_req.sub_category = "ridable_area";
    upload_req.file_name = "ridable_area_" + MachineInfo::dev_sn+".txt";
    upload_req.file_type = S3_FILE_TYPE_RID_AREA;
    upload_param = nlohmann::json(upload_req).dump();

    // 获取数据
    std::string str_rid_area_info;
    RemoteMapManager::Instance()->GetMapAllRidAreaInfo(str_rid_area_info);

    if (str_rid_area_info.empty()) {
        LOGE("MapAreaUploadThread::UploadRidAreaThread GetMapAllRidAreaInfo fail");
        is_rid_uploading_ = false;
        FileParamInfo::cur_used_area_id = "";
        FileParamInfo::has_uploaded_area_id = "";
        FileParamInfo::area_time = "";
        return;
    }

    while (is_rid_uploading_) {
        // 上传数据
        if (upload_inf_ptr_->StartUpload(upload_param, str_rid_area_info.c_str(), str_rid_area_info.length()) == 0) {
            LOGI("MapAreaUploadThread::UploadRidAreaThread success. update rid_area_time ... ");
            FileParamInfo::need_upload_rid_area = false;
            FileParamInfo::ridable_area_time = FileParamInfo::has_uploaded_rid_area_id = TimeUUID::generateUUID();
            break;
        } else {
            LOGE("MapAreaUploadThread::UploadRidAreaThread upload fail");
        }
        SleepMs(10000);
    }

    is_rid_uploading_ = false;
    LOGI("MapAreaUploadThread::UploadRidAreaThread End"); 
}

