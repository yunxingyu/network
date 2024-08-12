#include "ota_download.h"
#include <future>
#include "iot_environment.h"
#include "service_manager.h"

OtaDownload::OtaDownload(ServiceManager *service_manager_ptr) : service_manager_ptr_(service_manager_ptr) {
    
}

void OtaDownload::OnInit()
{
    storage_factory_ptr_ = service_manager_ptr_->getIotEnv()->GetIotCloudStorageFactoryPtr();

}

    //阻塞式
bool OtaDownload::StartDownLoad()
{
    {
        std::lock_guard<std::mutex> lock(download_mutex_);
        if(is_download_finish_){
            return false;
        }

        is_download_finish_ = false;
    }

    download_obj_ = storage_factory_ptr_->CreateObj();
    std::future<void> upload_future = std::async(std::launch::async, [this](const std::string& param){
        int iRet = download_obj_->DownLoadFile(param);
        is_download_success_ = iRet == 0 ? true : false;
        is_download_finish_ = true;

    }, "param");

    return true;
}

void OtaDownload::StopDownLoad()
{
    if(download_obj_ != nullptr){
        download_obj_->Stop();
    }
}

bool OtaDownload::isDownloadFinish(bool& is_download_result)
{
    is_download_result = is_download_success_;
    return is_download_finish_;
}