#include "record_cloud_handle.h"
#include "ld_log.h"
#include "path_util.h"
#include "dev_data_status.h"
#include "file_utils.h"
#include "file_param_info.h"
#include <ctime>
#include <filesystem>

#define  MOW_RECORD_PATH_DIR "/mnt/UDISK/mow_record"  //割草记录文件存储位置

namespace fs = std::filesystem;

RecordCloudHandle::RecordCloudHandle()
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    if(!fs::exists(mow_record_dir)){
        fs::create_directory(mow_record_dir);
    }
}

void RecordCloudHandle::OnInit()
{
    std::set<std::string> file_vec;
    GetNotUploadFile(file_vec, true);
}

void RecordCloudHandle::GetNotUploadFile(std::set<std::string>& file_vec, bool is_delete)
{
    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    std::vector<std::string> file_list;
    FileUtils::GetRegFileListWaitoutDots(mow_record_dir, file_list);
    for (auto& file : file_list)
    {
        std::string record_time; 
        if (file.find("record_data_") != std::string::npos)
        {
            record_time = file.substr(12, file.find(".txt")-7);
        }
        else if(file.find("_path.txt") != std::string::npos){
            record_time = file.substr(0, file.find("_path.txt"));
        }
        else if(file.find("_map.txt") != std::string::npos){
            record_time = file.substr(0, file.find("_map.txt"));
        }

        if(!record_time.empty()){
            if(IsOutTime(record_time) && is_delete){
                std::string file_path = mow_record_dir + "/" + file;
                FileUtils::RemoveFile(file_path.c_str());
                LOGE("delete file %s", file_path.c_str());
            }else{
                file_vec.insert(record_time);
            }
        }
    }
}

void RecordCloudHandle::StartUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    if (is_thread_finish_)
    {
        stop_thread_ = false;
        is_thread_finish_ = false;
        std::thread(&RecordCloudHandle::UploadThread, this).detach();
    }
}

void RecordCloudHandle::StopUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    if (!stop_thread_)
    {
        stop_thread_ = true;
    }
}


void RecordCloudHandle::SaveMowRecord()
{
    LOGD("RecordCloudHandle::SaveMowRecord===");
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    char mow_report_time[128] = {0};
    snprintf(mow_report_time, sizeof(mow_report_time), "%02d%02d%02d_%02d%02d%02d",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    
    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    if(!fs::exists(mow_record_dir)){
        fs::create_directory(mow_record_dir);
    }

    // 写入割草记录数据
    nlohmann::json mow_record_json;
    PathUtil::Instance()->GetMowRecordData(mow_record_json, mow_report_time); // 获取割草记录数据
    std::string mow_data = mow_record_json.dump();
    std::string mow_record_file = mow_record_dir + "/" + "record_data_" + mow_report_time + ".txt";
    if (FileUtils::FileExist(mow_record_file.c_str()) == false) {
        FileUtils::CreateEmptyFile(mow_record_file.c_str());
        FileUtils::WriteBinaryFile(mow_record_file.c_str(), mow_data.c_str(), mow_data.length());
    }else{
        FileUtils::WriteBinaryFile(mow_record_file.c_str(), mow_data.c_str(), mow_data.length());
    }

    // 写入割草路径数据
    MowPath mow_path;
    uint64_t path_id = 0;
    uint32_t start_pos = 0;
    if(PathUtil::Instance()->GetPathData(0, mow_path, start_pos, false)){
        path_id = mow_path.path_id;
        std::string str_path_data;
        PathUtil::Instance()->ParsePathData(mow_path, 0, str_path_data);

        std::string mow_record_path_file = mow_record_dir + "/" + mow_report_time + "_path.txt";
        if (FileUtils::FileExist(mow_record_path_file.c_str()) == false) {
            FileUtils::CreateEmptyFile(mow_record_path_file.c_str());
            FileUtils::WriteBinaryFile(mow_record_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
        }else{
            FileUtils::WriteBinaryFile(mow_record_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
        }
    }

    // 写入割草地图数据
    MapData map_data;
    if(PathUtil::Instance()->GetMapData(map_data)){
        uint64_t map_id = map_data.GetId();
        if(map_id == 0){
            LOGE("shm map id is 0!");
        }else{
            std::vector<char> map_buffer;
            uint64_t map_buffer_len;
            PathUtil::Instance()->ParseMapData(map_data, path_id, map_buffer, map_buffer_len);

            std::string mow_record_map_file = mow_record_dir + "/" + mow_report_time + "_map.txt";

            if (FileUtils::FileExist(mow_record_map_file.c_str()) == false) {
                FileUtils::CreateEmptyFile(mow_record_map_file.c_str());
                FileUtils::WriteBinaryFile(mow_record_map_file.c_str(), map_buffer.data(), map_buffer_len);
            }else{
                FileUtils::WriteBinaryFile(mow_record_map_file.c_str(), map_buffer.data(), map_buffer_len);
            }

            FileParamInfo::cur_record_time = mow_report_time;
        }
    }
}

void RecordCloudHandle::DeleteMowRecord()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;

    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    if(!fs::exists(mow_record_dir)){
        fs::create_directory(mow_record_dir);
    }else{
        fs::remove_all(mow_record_dir);
    }

    fs::create_directory(mow_record_dir);

    FileParamInfo::cur_record_time = "";
    FileParamInfo::record_file_name = "";
}

void RecordCloudHandle::UploadThread()
{
    std::string report_time = FileParamInfo::cur_record_time;
    LOGD("RecordCloudHandle::UploadThread Start===========%s", report_time.c_str());
    if(!report_time.empty()){
        UploadRecord(report_time);
    }

    // 上传文件
    while (!stop_thread_)
    {
        std::set<std::string> file_time_set;
        GetNotUploadFile(file_time_set, true);
        for (auto& file_time : file_time_set)
        {
            UploadRecord(file_time);
        }
    }

    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
    }

    is_thread_finish_ = false;
    LOGD("RecordCloudHandle::UploadThread End===========");
}

int RecordCloudHandle::UploadRecord(std::string record_time)
{
    LOGD("RecordCloudHandle::UploadRecord===========%s", record_time.c_str());
    //获取上传文件名称
    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    std::string mow_record_file = mow_record_dir + "/" + "record_data_" + record_time + ".txt";
    std::string mow_record_map_file = mow_record_dir + "/" + record_time + "_map.txt";
    std::string mow_record_path_file = mow_record_dir + "/" + record_time + "_path.txt";

    if(!fs::exists(mow_record_file) && !fs::exists(mow_record_map_file) && !fs::exists(mow_record_path_file)){
        // 上传文件
        LOGE("mow_record_file is not exist, file %s", mow_record_file.c_str());
        return -1;
    }

    // 上传文件参数
    std::string upload_mow_record_param;
    std::string upload_record_map_param;
    std::string upload_record_path_param;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_mow_record_req; // 上传文件请求
    upload_mow_record_req.category = "record";
    upload_mow_record_req.sub_category = "record";
    upload_mow_record_req.file_name = "record_data_" + record_time + ".txt";

    upload_mow_record_param = nlohmann::json(upload_mow_record_req).dump();

    S3Protocol::UploadFileRequest upload_record_map_req; // 上传文件请求
    upload_record_map_req.category = "device";
    upload_record_map_req.sub_category = "map";
    upload_record_map_req.file_name = record_time + "_map.txt";

    upload_record_map_param = nlohmann::json(upload_mow_record_req).dump();

    S3Protocol::UploadFileRequest upload_record_path_req; // 上传文件请求
    upload_record_path_req.category = "device";
    upload_record_path_req.sub_category = "path";
    upload_record_path_req.file_name = record_time + "_path.txt";

    upload_record_path_param = nlohmann::json(upload_record_path_req).dump();
#endif

    while(!stop_thread_)
    {
        LOGE("upload mow_record is start");
        // 上传report数据
        while(!stop_thread_){
            if(!fs::exists(mow_record_file)){
                break;
            }
            if(UploadDataToCloud(upload_mow_record_param, mow_record_file) != 0){
                LOGE("upload mow_record is fail, file %s", mow_record_file.c_str());
                if(stop_thread_){
                    LOGE("upload mow_record is fail, by other stop thread");
                    return -1;
                }
            }else{
                LOGD("upload mow_record is success, file %s", mow_record_file.c_str());
                FileUtils::RemoveFile(mow_record_file);
                break;
            }
        }  

        // 上传地图数据
        while(!stop_thread_){
            if(!fs::exists(mow_record_map_file)) {
                break;
            }
            if(UploadDataToCloud(upload_record_map_param, mow_record_map_file) != 0){
                LOGE("upload mow_record is fail, file %s", mow_record_map_file.c_str());
                if(stop_thread_){
                    LOGE("upload mow_record is fail, by other stop thread");
                    return -1;
                }
            }else{
                LOGD("upload mow_record is success, file %s", mow_record_map_file.c_str());
                FileUtils::RemoveFile(mow_record_map_file);
                break;
            }
        }  

        // 上传路径数据
        while(!stop_thread_){
            if(!fs::exists(mow_record_path_file)){
                break;
            }
            if(UploadDataToCloud(upload_record_path_param, mow_record_path_file) != 0){
                LOGE("upload mow_record is fail, file %s", mow_record_path_file.c_str());
                if(stop_thread_){
                    LOGE("upload mow_record is fail, by other stop thread");
                    return -1;
                }
            }else{
                LOGD("upload mow_record is success, file %s", mow_record_path_file.c_str());
                FileUtils::RemoveFile(mow_record_path_file);
                break;
            }   
        }

        if(record_time == FileParamInfo::cur_record_time){
            FileParamInfo::record_file_name = record_time;
        }
        // 获取
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        return 0;
    }

    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
    }

    return 0;
}

int RecordCloudHandle::UploadDataToCloud(const std::string& upload_param,  const std::string& file_name)
{
    bool upload_result = false; // 上传结果
    LOGD("RecordCloudHandle::UploadDataToCloud Start %s", upload_param.c_str());
    upload_inf_ptr_->StartUpload(upload_param, file_name);
    while(!stop_thread_)
    {
        if(upload_inf_ptr_->IsUploadFinished(upload_result))
        {
            if(upload_result){
                LOGD("RecordCloudHandle::UploadDataToCloud Success");
                return 0;
            }else{
                return -1;
                LOGD("RecordCloudHandle::UploadDataToCloud Success");
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    
    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
        return -1;
    }

    return -1;
}

bool RecordCloudHandle::IsOutTime(std::string time_str)
{
    try{
        struct tm tmTime;
        tmTime.tm_year = std::stoi(time_str.substr(0, 4)) -1900;
        tmTime.tm_mon = std::stoi(time_str.substr(4, 2)) - 1;
        tmTime.tm_mday = std::stoi(time_str.substr(6, 2));
        tmTime.tm_hour = std::stoi(time_str.substr(9, 2));
        tmTime.tm_min = std::stoi(time_str.substr(11, 2));
        tmTime.tm_sec = std::stoi(time_str.substr(13, 2));
    
        time_t file_time = mktime(&tmTime);

        if(file_time == -1){
            return false;
        }
        time_t currentTime = time(NULL);

        if(currentTime - file_time < 0){
            return true;
        }
        if(currentTime - file_time > (60 * 60 * 48)){
            return true;
        }
    }catch(...)
    {
        LOGE("time_str is error");
        return true;
    }

    return false;
}
