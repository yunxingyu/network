#include "cloud_upload_inf.h"
#include <future>

#include "model_manager.h"

CloudUploadInf::CloudUploadInf()
{
}

bool CloudUploadInf::StartUpload(const std::string& upload_param, const std::string& file_path)
{
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if(!is_upload_finish_){
        return false;
    }

    is_upload_finish_ = false;
    upload_obj_ = ModelManager::Instance()->CreateCloudStorageModel();

    if(upload_progress_callback_){
        upload_obj_->RegisterUploadProgress(upload_progress_callback_);
    }
    
    std::future<void> upload_future = std::async(std::launch::async, [this](const std::string& param, const std::string& file_path){
        int iRet = upload_obj_->UploadFile(param, file_path);
        is_upload_success_ = iRet == 0 ? true : false;
        is_upload_finish_ = true;

    }, upload_param, file_path);

    return true;
}

bool CloudUploadInf::StartUpload(const std::string& upload_param, const char* file_data, uint64_t len)
{
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if(!is_upload_finish_){
        return false;
    }

    is_upload_finish_ = false;
    upload_obj_ = ModelManager::Instance()->CreateCloudStorageModel();

    if(upload_progress_callback_){
        upload_obj_->RegisterUploadProgress(upload_progress_callback_);
    }
    
    std::future<void> upload_future = std::async(std::launch::async, [this](const std::string& param, const char* file_data, uint64_t len){
        int iRet = upload_obj_->UploadFile(param, file_data, len);
        is_upload_success_ = iRet == 0 ? true : false;
        is_upload_finish_ = true;

    }, upload_param, file_data, len);
    return true;
}


void CloudUploadInf::StopUpload()
{
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if(!is_upload_finish_){
        upload_obj_->Stop();
    }
}

bool CloudUploadInf::IsUploadFinished(bool& is_success)
{
    if(is_upload_finish_){
        is_success = is_upload_success_;
    }

    return is_upload_finish_;
}

void CloudUploadInf::RegisterUploadProgressCallback(std::function<void(int)> callback)
{
    upload_progress_callback_ = std::move(callback);
}