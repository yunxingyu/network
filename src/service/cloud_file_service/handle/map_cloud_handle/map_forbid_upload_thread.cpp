#include "map_forbid_upload_thread.h"
#include "path_util.h"
#include "dev_param_info.h"
#include "dev_data_status.h"
#include "date_time.h"

MapForbidUploadThread::MapForbidUploadThread() 
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
}

void MapForbidUploadThread::OnInit()
{

}

bool MapForbidUploadThread::SetUploadInfo(int forbid_time)
{
    if(DevParamInfo::uploaded_forbidden_time() != forbid_time){
        is_need_upload_forbid_ = true;
        forbid_time_ = forbid_time;
        return true;
    }
    return false;
}

void MapForbidUploadThread::StartUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    if(is_thread_finish_){
        is_thread_finish_ = false;
        stop_thread_ = false;
    }
    std::thread(&MapForbidUploadThread::UploadThread, this).detach();
}

void MapForbidUploadThread::StopUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;
}

void MapForbidUploadThread::UploadThread()
{
    LOGI("MapForbidUploadThread::UploadThread Start");
    if(upload_inf_ptr_ == nullptr){
        is_thread_finish_ = true;
        stop_thread_ = true;
        LOGI("MapForbidUploadThread::UploadThread End");
        return;
    }

    std::string str_upload_data;
    nlohmann::json root_json;
    if(is_need_upload_forbid_){
        LOGD("read forbid path data");
        PathUtil::Instance()->GetRemoteForbidData(root_json);
    }

    if(root_json.is_null() || root_json.empty()){
        LOGE("map remote forbid path is empty");
        LOGI("MapForbidUploadThread::UploadThread End");
        is_thread_finish_ = true;
        LOGI("MapForbidUploadThread::UploadThread End");
        return;
    }

    str_upload_data = root_json.dump();

    std::string upload_param;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
    upload_req.category = "device";
    upload_req.sub_category = "path";
    upload_req.file_name = "forbid_" + DevParamInfo::dev_sn+".txt";

    upload_param = nlohmann::json(upload_req).dump();
#endif

    // 上传直到成功，或者被外界中断
    while(!stop_thread_){
        // 上传数据
        if(!UploadDataToCloud(upload_param, str_upload_data.c_str(), str_upload_data.length()) != 0){
            LOGE("upload map remote forbid path is fail");
            if(stop_thread_){
                LOGI("upload map remote forbid path is fail, by other stop thread");
                break;
            }
        }else{
            DevDataStatus::forbid_time = GetCurrentTickMs();
            DevParamInfo::uploaded_forbidden_time = forbid_time_;
            break;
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
                return -1;
            }else{
                LOGD("MapForbidUploadThread::UploadDataToCloud Fail");
                return 0;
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