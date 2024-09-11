#include "map_forbid_upload_thread.h"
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

MapForbidUploadThread::MapForbidUploadThread() 
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
}

void MapForbidUploadThread::OnInit()
{

}

void MapForbidUploadThread::StartUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    if(is_thread_finish_){
        is_thread_finish_ = false;
        stop_thread_ = false;
        std::thread(&MapForbidUploadThread::UploadThread, this).detach();
    }
}

void MapForbidUploadThread::StopUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;
}

void MapForbidUploadThread::UploadThread()
{
    LOGI("MapForbidUploadThread::UploadThread Start");
    if(FileParamInfo::cur_used_forbid_id() == FileParamInfo::has_uploaded_forbid_id()){
        LOGD("cur forbid id %s is same as has uploaded forbid id %s, no need to upload, MapForbidUploadThread::UploadThread End", 
            FileParamInfo::cur_used_forbid_id().c_str(), FileParamInfo::has_uploaded_forbid_id().c_str());
        return;
    }

    std::string has_uploading_forbid_time = FileParamInfo::cur_used_forbid_id();

    if(upload_inf_ptr_ == nullptr){
        is_thread_finish_ = true;
        stop_thread_ = true;
        LOGI("MapForbidUploadThread::UploadThread End");
        return;
    }

    std::string upload_param;
    std::string forbid_file_name = REMOTE_FORBID_AREA;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
    upload_req.category = "device";
    upload_req.sub_category = "path";
    upload_req.file_name = "forbid_" + MachineInfo::dev_sn+".txt";

    upload_param = nlohmann::json(upload_req).dump();
#endif
    // 获取数据
    std::string str_forbid_info;
    RemoteMapManager::Instance()->GetForbidInfo(str_forbid_info);

    if(str_forbid_info.empty()){
        LOGE("MapForbidUploadThread::UploadThread GetForbidInfo fail");
        is_thread_finish_ = true;
        FileParamInfo::cur_used_forbid_id = "";
        FileParamInfo::forbid_time = "";
        return;
    }
    // 上传直到成功，或者被外界中断
    while(!stop_thread_){
        // 上传数据
        if(UploadDataToCloud(upload_param, str_forbid_info.c_str(), str_forbid_info.length()) == 0){
            FileParamInfo::forbid_time = has_uploading_forbid_time;
            FileParamInfo::has_uploaded_forbid_id = has_uploading_forbid_time;
        }else{
            LOGE("MapForbidUploadThread::UploadThread upload fail");
        }
    }   

    is_thread_finish_ = true;
    LOGI("MapForbidUploadThread::UploadThread End"); 
}


int MapForbidUploadThread::UploadDataToCloud(const std::string& upload_param, const char* file_data, uint64_t len)
{
    bool upload_result = false; // 上传结果
    upload_inf_ptr_->StartUpload(upload_param, file_data, len);
    while(!stop_thread_)
    {
        if(upload_inf_ptr_->IsUploadFinished(upload_result))
        {
            if(upload_result){
                LOGD("MapForbidUploadThread::UploadDataToCloud Success");
                return 0;
            }else{
                LOGD("MapForbidUploadThread::UploadDataToCloud Fail");
                return -1;
            }
        }

        // 上传文件已更改，结束上传，重新上传
        if(FileParamInfo::cur_used_forbid_id()!= has_uploading_forbid_time_){
            LOGD("MapForbidUploadThread::UploadDataToCloud has change, stop upload");
            upload_inf_ptr_->StopUpload();
            return -1;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    
    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
        LOGI("upload map remote forbid path is fail, by other stop thread");
        return -1;
    }

    return -1;
}

bool MapForbidUploadThread::SaveDataToForbidFile()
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

void MapForbidUploadThread::ClearForbidFile()
{
    std::string area_info_json = "{\"forbid_areas\":[]}";
    if (FileUtils::FileExist(REMOTE_FORBID_AREA) == false) {
        FileUtils::CreateEmptyFile(REMOTE_FORBID_AREA);
        FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, area_info_json.c_str(), area_info_json.size());
    }else{
        FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, area_info_json.c_str(), area_info_json.size());
    }
}