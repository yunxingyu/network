#include "cloud_upload_inf.h"
#include <future>

#include "model_manager.h"
#include "time_uuid.h"

CloudUploadInf::CloudUploadInf() {
    upload_obj_ = ModelManager::Instance()->CreateCloudStorageModel();
}

bool CloudUploadInf::StartUpload(const std::string &upload_param, const std::string &file_path, int timeout) {
    LOGD("StartUpload file%s", upload_param.c_str());

    std::lock_guard<std::mutex> lock(upload_mutex_);
    if (!is_upload_finish_) {
        return false;
    }

    is_upload_finish_ = false;

    if (upload_progress_callback_) {
        upload_obj_->RegisterUploadProgress(upload_progress_callback_);
    }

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

    if (upload_progress_callback_) {
        upload_obj_->RegisterUploadProgress(upload_progress_callback_);
    }

    std::thread([this, upload_param, file_data, len, timeout]() {
        int iRet = upload_obj_->UploadFile(upload_param, file_data, len, timeout);
        is_upload_success_ = iRet == 0 ? true : false;
        is_upload_finish_ = true;
    }).detach();

    return true;
}

void CloudUploadInf::StopUpload() {
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if (!is_upload_finish_) {
        upload_obj_->Stop();
    }
}

bool CloudUploadInf::IsUploadFinished(bool &is_success) {
    if (is_upload_finish_) {
        is_success = is_upload_success_;
    }

    return is_upload_finish_;
}

void CloudUploadInf::RegisterUploadProgressCallback(std::function<void(int)> callback) {
    upload_progress_callback_ = std::move(callback);
}

void CloudUploadInf::RegisterFinishCallBack(std::function<void()> callback) {
    finish_callback_ = std::move(callback);
}