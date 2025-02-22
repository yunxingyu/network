#include "cloud_upload_inf.h"
#include <future>

#include "model_manager.h"
#include "time_uuid.h"

CloudUploadInf::CloudUploadInf() {
    upload_obj_ = ModelManager::Instance()->CreateCloudStorageModel();
    LOGW("upload_obj_:%p", upload_obj_.get());
}

bool CloudUploadInf::StartUpload(const std::string &upload_param, const std::string &file_path, int timeout) {
    LOGD("StartUpload file:%s", upload_param.c_str());

    std::lock_guard<std::mutex> lock(upload_mutex_);
    if (!is_upload_finish_) {
        return false;
    }

    is_upload_finish_ = false;
    std::thread([this, upload_param, file_path, timeout]() {
        int iRet = upload_obj_->UploadFile(upload_param, file_path, timeout);
        is_upload_success_ = iRet == 0 ? true : false;
        is_upload_finish_ = true;
    }).detach();

    return true;
}

bool CloudUploadInf::StartUpload(const std::string &upload_param, const char *file_data, uint64_t len, int timeout) {
    LOGD("StartUpload data %s", upload_param.c_str());
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if (!is_upload_finish_) {
        return false;
    }

    is_upload_finish_ = false;
    upload_obj_ = ModelManager::Instance()->CreateCloudStorageModel();

    std::thread([this, upload_param, file_data, len, timeout]() {
        int iRet = upload_obj_->UploadFile(upload_param, file_data, len, timeout);
        is_upload_success_ = iRet == 0 ? true : false;
        is_upload_finish_ = true;
    }).detach();

    return true;
}

bool CloudUploadInf::IsUploadFinished(bool &is_success) {
    if (is_upload_finish_) {
        is_success = is_upload_success_;
    }

    return is_upload_finish_;
}

void CloudUploadInf::RegisterFinishCallBack(std::function<void()> callback) {
    finish_callback_ = std::move(callback);
}