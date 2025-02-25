#include "cloud_download_inf.h"
#include <future>
#include <nlohmann/json.hpp>
#include "model_manager.h"
#include "time_uuid.h"

CloudDownloadInf::CloudDownloadInf()
{
    download_obj_ = ModelManager::Instance()->CreateCloudStorageModel();
}

bool CloudDownloadInf::StartDownLoad(const std::string& param, std::function<void(int)> callback, int timeout)
{
    LOGD("StartDownLoad %s", param.c_str());
    std::lock_guard<std::mutex> lock(download_mutex_);
    if(!is_download_finish_){
        return false;
    }

    is_download_finish_ = false;
    if (callback) {
        std::thread([this, param, timeout, callback]() {
            int iRet = download_obj_->DownLoadFile(param, timeout, callback);
            is_download_success_ = iRet == 0 ? true : false;
            is_download_finish_ = true;
        }).detach();
    } else {
        std::thread([this, param, timeout]() {
            int iRet = download_obj_->DownLoadFile(param, timeout);
            is_download_success_ = iRet == 0 ? true : false;
            is_download_finish_ = true;
        }).detach();
    }

    return true;
}

bool CloudDownloadInf::StartDownLoad(const std::string& param, int timeout)
{
    LOGD("StartDownLoad %s", param.c_str());
    std::lock_guard<std::mutex> lock(download_mutex_);
    if(!is_download_finish_){
        return false;
    }

    is_download_finish_ = false;
    download_obj_ = ModelManager::Instance()->CreateCloudStorageModel();
    
    std::thread([this, param, timeout](){
        int iRet = download_obj_->DownLoadFile(param, timeout);
        is_download_success_ = iRet == 0 ? true : false;
        is_download_finish_ = true;
    }).detach();

    return true;
}

bool CloudDownloadInf::IsDownloadFinished(bool& is_success)
{
    if(is_download_finish_){
        is_success = is_download_success_;
    }

    return is_download_finish_;
}

void CloudDownloadInf::StopDownload() {
    download_obj_->StopCurrentTask();
}

void CloudDownloadInf::ResetDownload() {
    download_obj_->ResetCurlTask();
}