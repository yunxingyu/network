#include "ota_download.h"
#include <future>
#include "iot_environment.h"
#include "service_manager.h"
#include "dev_model_status.h"

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

OtaDownload::OtaDownload(ServiceManager *service_manager_ptr) : service_manager_ptr_(service_manager_ptr) {
    
}

void OtaDownload::OnInit()
{
    storage_factory_ptr_ = service_manager_ptr_->getIotEnv()->GetCloudStorageFactoryPtr();
}

    //阻塞式
bool OtaDownload::StartDownLoad(const std::string& ota_param)
{
    std::string str_down_param;

#if IOT_PLATFORM == AWS_IOT

    try{
        nlohmann::json root_json = nlohmann::json::parse(ota_param);
        Protocol::OtaStart protocol_data = root_json;

        S3Protocol::DownLoadFileRequest down_req;
        down_req.url = protocol_data.url;
        down_req.file_path = "";
        str_down_param = nlohmann::json(down_req).dump();
    }
    catch (nlohmann::json::parse_error& e){
        std::cout << "parse ota message error: " << e.what() << std::endl;
        return false;
    }
#endif

    {
        std::lock_guard<std::mutex> lock(download_mutex_);
        if(is_download_finish_){
            return false;
        }

        is_download_finish_ = false;
    }

    DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::DOWNLOADING;

    download_obj_ = storage_factory_ptr_->CreateObj();
    std::future<void> upload_future = std::async(std::launch::async, [this](const std::string& param){
        int iRet = download_obj_->DownLoadFile(param);
        is_download_success_ = iRet == 0 ? true : false;
        is_download_finish_ = true;

        if(is_download_success_){
            DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::DOWNLOAD_SUCCESS;
        }else{
            DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::FAILED;
        }

    }, str_down_param);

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

void OtaDownload::DownLoadProgress(int progress)
{
    DevModelStatus::ota_status.ota_progress = progress;
}