#include "map_forbid_upload_thread.h"
#include "path_util.h"
#include "dev_param_info.h"
#include "file_param_info.h"
#include "machine_info.h"
#include "dev_data_status.h"
#include "date_time.h"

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

void MapForbidUploadThread::SaveForbidData()
{   
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;

    PathUtil::Instance()->SaveRemoteForbidData();

    
    char str_time_str[32] = {0};
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    snprintf(str_time_str, sizeof(str_time_str), "%02d%02d%02d%02d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    
    FileParamInfo::cur_used_path_id = str_time_str;
}

void MapForbidUploadThread::DeleteForbidData()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;

    PathUtil::Instance()->ClearRemoteForbidData();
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

    std::string str_upload_data;
    nlohmann::json root_json;
    LOGD("read forbid path data");
    PathUtil::Instance()->GetRemoteForbidData(root_json);

    if(root_json.is_null() || root_json.empty()){
        LOGE("map remote forbid path is empty, MapForbidUploadThread::UploadThread End");
        is_thread_finish_ = true;
        return;
    }

    str_upload_data = root_json.dump();

    std::string upload_param;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
    upload_req.category = "device";
    upload_req.sub_category = "path";
    upload_req.file_name = "forbid_" + MachineInfo::dev_sn+".txt";

    upload_param = nlohmann::json(upload_req).dump();
#endif

    // 上传直到成功，或者被外界中断
    while(!stop_thread_){
        // 上传数据
        if(UploadDataToCloud(upload_param, str_upload_data.c_str(), str_upload_data.length()) == 0){
            FileParamInfo::forbid_time = has_uploading_forbid_time;
            FileParamInfo::has_uploaded_forbid_id = has_uploading_forbid_time;
        }else{
            LOGE("MapForbidUploadThread::UploadThread upload fail");
        }
    }   

    is_thread_finish_ = true;
    LOGI("MapForbidUploadThread::UploadThread End"); 
}


int MapForbidUploadThread::UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len)
{
    bool upload_result = false; // 上传结果
    upload_inf_ptr_->StartUpload(upload_param, data, len);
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