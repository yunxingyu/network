#include "map_data_upload_thread.h"
#include "path_util.h"
#include "dev_param_info.h"
#include "machine_info.h"
#include "dev_data_status.h"
#include "date_time.h"
#include "file_param_info.h"
#include "file_utils.h"
#include <filesystem>

#define  MOW_MAP_PATH_DIR "/mnt/UDISK/mow_map"  //割草记录文件存储位置

namespace fs = std::filesystem;

MapDataUploadThread::MapDataUploadThread() 
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
    std::string map_path_dir = MOW_MAP_PATH_DIR;
    if(!fs::exists(map_path_dir)){
        fs::create_directory(map_path_dir);
    }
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

void MapDataUploadThread::SaveMapData()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;

    char str_time_str[32] = {0};
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    snprintf(str_time_str, sizeof(str_time_str), "%02d%02d%02d%02d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    
    std::string map_path_dir = MOW_MAP_PATH_DIR;
    if(!fs::exists(map_path_dir)){
        fs::create_directory(map_path_dir);
    }

    // 写入割草地图数据
    std::string str_path_data;
    uint64_t path_id = 0;
    uint32_t pos = 0;
    if(PathUtil::Instance()->GetTaskPathData(0, str_path_data, pos, path_id)){
        std::string map_path_file = map_path_dir + "/path_" + MachineInfo::dev_sn + ".txt";
        if (FileUtils::FileExist(map_path_file.c_str()) == false) {
            FileUtils::CreateEmptyFile(map_path_file.c_str());
            FileUtils::WriteBinaryFile(map_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
        }else{
            FileUtils::WriteBinaryFile(map_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
        }
    }

    std::vector<char> map_buffer;
    uint64_t map_len;
    if(PathUtil::Instance()->GetRemoteMapData(map_buffer, map_len, path_id)){
        std::string map_data_file = map_path_dir + "/map_" + MachineInfo::dev_sn + ".txt";
        if (FileUtils::FileExist(map_data_file.c_str()) == false) {
            FileUtils::CreateEmptyFile(map_data_file.c_str());
            FileUtils::WriteBinaryFile(map_data_file.c_str(), map_buffer.data(), map_len);
        }else{
            FileUtils::WriteBinaryFile(map_data_file.c_str(), map_buffer.data(), map_len);
        }
    }else{
        LOGE("GetRemoteMapData failed");
        FileParamInfo::path_id = 0;
        FileParamInfo::cur_used_map_id = "";
        FileParamInfo::cur_used_path_id = "";

        FileParamInfo::map_time = "";
        FileParamInfo::path_time = "";
        return;
    }

    FileParamInfo::path_id = path_id;
    FileParamInfo::cur_used_map_id = str_time_str;
    FileParamInfo::cur_used_path_id = str_time_str;
}

void MapDataUploadThread::DeleteMapData()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;

    std::string map_path_dir = MOW_MAP_PATH_DIR;
    if(!fs::exists(map_path_dir)){
        fs::create_directory(map_path_dir);
    }

    std::string map_path_file = map_path_dir + "/path_" + MachineInfo::dev_sn + ".txt";
    std::string map_data_file = map_path_dir + "/map_" + MachineInfo::dev_sn + ".txt";

    if (FileUtils::FileExist(map_path_file.c_str()) == true) {
        FileUtils::RemoveFile(map_path_file.c_str());
    }

    if (FileUtils::FileExist(map_data_file.c_str()) == true) {
        FileUtils::RemoveFile(map_data_file.c_str());
    }

    FileParamInfo::path_id = 0;
    FileParamInfo::cur_used_map_id = "";
    FileParamInfo::cur_used_path_id = "";

    FileParamInfo::map_time = "";
    FileParamInfo::path_time = "";
}

void MapDataUploadThread::UploadThread()
{
    LOGI("MapDataUploadThread::UploadThread Start");
    if(upload_inf_ptr_ == nullptr){
        is_thread_finish_ = true;
        stop_thread_ = true;
        LOGI("MapDataUploadThread::UploadThread End");
        return;
    }
    bool is_need_upload_map =  false;
    bool is_need_upload_path = false;

    LOGI("cur_used_map_id:%s, has_uploaded_map_id:%s, cur_used_path_id:%s, has_uploaded_path_id:%s",   
         FileParamInfo::cur_used_map_id().c_str(), FileParamInfo::has_uploaded_map_id().c_str(),
        FileParamInfo::cur_used_path_id().c_str(), FileParamInfo::has_uploaded_path_id().c_str());

    if(FileParamInfo::cur_used_map_id() != FileParamInfo::has_uploaded_map_id() && (!FileParamInfo::cur_used_map_id().empty())){
        is_need_upload_map = true;
        has_uploading_map_id_ = FileParamInfo::cur_used_map_id();
    }

    if(FileParamInfo::cur_used_path_id() != FileParamInfo::has_uploaded_path_id() && (!FileParamInfo::cur_used_path_id().empty())){
        is_need_upload_path = true;
        has_uploading_path_id_ = FileParamInfo::cur_used_path_id();
    }

    std::string map_path_dir = MOW_MAP_PATH_DIR;
    std::string str_map_path_file = map_path_dir + "/path_" + MachineInfo::dev_sn + ".txt";
    std::string str_map_data_file = map_path_dir + "/map_" + MachineInfo::dev_sn + ".txt";
    
    std::string map_data_upload_param;
    std::string map_border_path_upload_param;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest map_data_upload_req; // 上传文件请求
    map_data_upload_req.category = "device";
    map_data_upload_req.sub_category = "map";
    map_data_upload_req.file_name = "map_" + MachineInfo::dev_sn+".txt";
    map_data_upload_param = nlohmann::json(map_data_upload_req).dump();

    S3Protocol::UploadFileRequest map_border_path_upload_req; // 上传文件请求
    map_border_path_upload_req.category = "device";
    map_border_path_upload_req.sub_category = "path";
    map_border_path_upload_req.file_name = "path_" + MachineInfo::dev_sn+".txt";
    map_border_path_upload_param = nlohmann::json(map_border_path_upload_req).dump();
#endif

    // 上传地图
    if(is_need_upload_map){

        while(!stop_thread_){
            if(fs::exists(str_map_data_file))
            {
                if(UploadDataToCloud(map_data_upload_param, str_map_data_file) != 0){
                    LOGE("upload map data is fail");
                }else{
                    FileParamInfo::map_time = has_uploading_map_id_;
                    FileParamInfo::has_uploaded_map_id = has_uploading_map_id_;
                    break;
                }
                if(stop_thread_){
                    LOGI("MapDataUploadThread::UploadThread End, upload map data is fail, by other stop thread");
                    is_thread_finish_ = true;
                    return;
                }
            }else{
                std::vector<char> map_buffer;
                uint64_t map_len;
                uint64_t path_id = FileParamInfo::path_id ;
                if(!PathUtil::Instance()->GetRemoteMapData(map_buffer, map_len, path_id)){
                    LOGE("MapDataUploadThread::UploadThread End, get map data is fail");
                    is_thread_finish_ = true;
                    return;
                }

                if(UploadDataToCloud(map_data_upload_param, map_buffer.data(), map_len) != 0){
                    LOGE("upload map data is fail");
                }else{
                    FileParamInfo::map_time = has_uploading_map_id_;
                    FileParamInfo::has_uploaded_map_id = has_uploading_map_id_;
                    return;
                }
                if(stop_thread_){
                    LOGI("MapDataUploadThread::UploadThread End, upload map data is fail, by other stop thread");
                    is_thread_finish_ = true;
                    return;
                }
            }

        }
    }
    if(MapInfoIsChanged()){
        LOGD("MapDataUploadThread::UploadDataToCloud has change, stop upload");
        is_thread_finish_ = true;
        return;
    }

    //上传路径
    if(is_need_upload_path){
        while(!stop_thread_){
            if(fs::exists(str_map_path_file)){
                if(UploadDataToCloud(map_border_path_upload_param, str_map_path_file) != 0){
                    LOGE("upload map data is fail");
                }else{
                    FileParamInfo::path_time = has_uploading_path_id_;
                    FileParamInfo::has_uploaded_path_id = has_uploading_path_id_;
                    break;
                }
                if(stop_thread_){
                    LOGI("MapDataUploadThread::UploadThread End, upload map path is fail, by other stop thread");
                    is_thread_finish_ = true;
                    return;
                }
            }else{
                LOGE("MapDataUploadThread::UploadThread End, map path file is not exist");
                is_thread_finish_ = true;
                return;
            }
        }
    }
    
    is_thread_finish_ = true;
    LOGI("MapDataUploadThread::UploadThread End");
}


int MapDataUploadThread::UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len)
{
    bool upload_result = false; // 上传结果
    LOGD("MapDataUploadThread::UploadDataToCloud Start %s", upload_param.c_str());
    upload_inf_ptr_->StartUpload(upload_param, data, len);
    while(!stop_thread_)
    {
        if(upload_inf_ptr_->IsUploadFinished(upload_result))
        {
            if(upload_result){
                LOGD("MapDataUploadThread::UploadDataToCloud Success");
                return 0;
            }else{
                LOGE("MapDataUploadThread::UploadDataToCloud Fail");
                return -1;
            }
        }

        if(MapInfoIsChanged()){
            LOGD("MapDataUploadThread::UploadDataToCloud has change, stop upload");
            upload_inf_ptr_->StopUpload();
            return -1;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    
    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
        return -1;
    }

    return -1;
}

int MapDataUploadThread::UploadDataToCloud(const std::string& upload_param, const std::string& file_path)
{
    bool upload_result = false; // 上传结果
    LOGD("MapDataUploadThread::UploadDataToCloud Start %s, file_path: %s", upload_param.c_str(), file_path.c_str());
    upload_inf_ptr_->StartUpload(upload_param, file_path);
    while(!stop_thread_)
    {
        if(upload_inf_ptr_->IsUploadFinished(upload_result))
        {
            if(upload_result){
                LOGD("MapDataUploadThread::UploadDataToCloud Success");
                return 0;
            }else{
                LOGE("MapDataUploadThread::UploadDataToCloud Fail");
                return -1;
            }
        }

        if(MapInfoIsChanged()){
            LOGD("MapDataUploadThread::UploadDataToCloud has change, stop upload");
            upload_inf_ptr_->StopUpload();
            return -1;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    
    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
        return -1;
    }

    return -1;
}

bool MapDataUploadThread::MapInfoIsChanged()
{
    if(FileParamInfo::cur_used_map_id() != has_uploading_map_id_){
        return true;
    }

    if(FileParamInfo::cur_used_path_id() != has_uploading_path_id_){
        return true;
    }
    return false;
}