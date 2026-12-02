#include "cloud_upload_inf.h"
#include <future>

#include "model_manager.h"
#include "time_uuid.h"

CloudUploadInf::CloudUploadInf() : 
    upload_obj_(ModelManager::Instance()->CreateCloudStorageModel()) {
    LOGI("CloudUploadInf: upload_obj_:%p", upload_obj_.get());
}

bool CloudUploadInf::StartUpload(const std::string &upload_param, const std::string &file_path, int timeout, std::function<void(int)> progress, std::string *s3_key) {
    LOGD("StartUpload file:%s", upload_param.c_str());

    std::lock_guard<std::mutex> lock(upload_mutex_);

    // UploadFile 返回 int: 0 表示成功，-1 表示失败
    // 转换为 bool: 0 -> true (成功), 非0 -> false (失败)
    return upload_obj_->UploadFile(upload_param, file_path, timeout, std::move(progress), s3_key) == 0;
}

bool CloudUploadInf::StartUpload(const std::string &upload_param, const char *file_data, uint64_t len, int timeout) {
    LOGD("StartUpload data %s", upload_param.c_str());
    std::lock_guard<std::mutex> lock(upload_mutex_);

    // UploadFile 返回 int: 0 表示成功，-1 表示失败
    // 转换为 bool: 0 -> true (成功), 非0 -> false (失败)
    return upload_obj_->UploadFile(upload_param, file_data, len, timeout) == 0;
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