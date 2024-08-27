#include "cloud_download_inf.h"
#include <future>
#include <nlohmann/json.hpp>
#include "model_manager.h"

CloudDownloadInf::CloudDownloadInf()
{
}

bool CloudDownloadInf::StartDownLoad(const std::string& download_url, const std::string& save_path)
{
    std::lock_guard<std::mutex> lock(download_mutex_);
    if(!is_download_finish_){
        return false;
    }

    is_download_finish_ = false;
    download_obj_ = ModelManager::Instance()->CreateCloudStorageModel();
    if(download_progress_callback_){
        download_obj_->RegisterDownLoadProgress(download_progress_callback_);
    }
    nlohmann::json json_obj = {{"url", download_url}, {"file_path", save_path}};
    std::future<void> download_future = std::async(std::launch::async, [this](const std::string& param){
        int iRet = download_obj_->DownLoadFile(param);
        is_download_success_ = iRet == 0 ? true : false;
        is_download_finish_ = true;

    }, json_obj.dump());

    return true;
}

void CloudDownloadInf::StopDownload()
{
    std::lock_guard<std::mutex> lock(download_mutex_);
    if(!is_download_finish_){
        download_obj_->Stop();
    }
}

bool CloudDownloadInf::IsDownloadFinished(bool& is_success)
{
    if(is_download_finish_){
        is_success = is_download_success_;
    }

    return is_download_finish_;
}

void CloudDownloadInf::RegisterDownloadProgressCallback(std::function<void(int)> callback)
{
    download_progress_callback_ = std::move(callback);
}