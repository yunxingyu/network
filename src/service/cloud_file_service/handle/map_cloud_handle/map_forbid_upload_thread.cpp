#include "map_forbid_upload_thread.h"
#include "path_util.h"
#include "dev_param_info.h"
#include "dev_data_status.h"
#include "date_time.h"

MapForbidUploadThread::MapForbidUploadThread(int forbid_time) 
    : forbid_time_(forbid_time)
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
    if(DevParamInfo::uploaded_forbidden_time() != forbid_time_){
        is_need_upload_forbid_ = true;
    }
}

void MapForbidUploadThread::OnInit()
{

}

void MapForbidUploadThread::StartUploadThread()
{
    if(is_need_upload_forbid_){
        std::thread(&MapForbidUploadThread::UploadThread, this).detach();
    }
}

void MapForbidUploadThread::StopUploadThread()
{

}

void MapForbidUploadThread::UploadThread()
{
    while (!stop_thread_)
    {
        if(upload_inf_ptr_ == nullptr){
            is_thread_finish_ = true;
            stop_thread_ = true;
            return;
        }
    }

    std::string str_upload_data;
    nlohmann::json root_json;
    PathUtil::Instance()->GetRemoteForbidData(root_json);

    if(root_json.is_null() || root_json.empty()){
        LOGE("map remote forbid path is empty");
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
                LOGE("upload map remote forbid path is fail, by other stop thread");
                return;
            }
        }else{
            DevDataStatus::forbid_time = GetCurrentTickMs();
            DevParamInfo::uploaded_forbidden_time = forbid_time_;
            break;
        }
    }    
}


int MapForbidUploadThread::UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len)
{
    bool upload_result = false; // 上传结果
    while(!stop_thread_)
    {
        if(upload_inf_ptr_->IsUploadFinished(upload_result))
        {
            if(upload_result){
                return -1;
            }else{
                return 0;
            }
        }

        upload_inf_ptr_->StartUpload(upload_param, data, len);
        std::this_thread::sleep_for(std::chrono::seconds(200));
    }
    
    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
        return -1;
    }

    return -1;
}