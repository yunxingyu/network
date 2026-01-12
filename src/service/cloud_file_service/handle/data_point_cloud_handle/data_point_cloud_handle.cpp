#include "data_point_cloud_handle.h"
#include "file_utils.h"
#include "ld_log.h"
#include "platform_type.h"
#include "model_manager.h"
#include "machine_info.h"
#include "date_time.h"
#include "default_config.h"
#include "file_param_info.h"
#include <nlohmann/json.hpp>

DataPointCloudHandle::DataPointCloudHandle() : 
    upload_inf_ptr_(std::make_shared<CloudUploadInf>()), 
    upload_obj_(ModelManager::Instance()->CreateCloudStorageModel()) {
    LOGW("DataPointCloudHandle: upload_obj_:%p", upload_obj_.get());
}

DataPointCloudHandle::~DataPointCloudHandle() {
    thread_running_status_ = false;

    if (upload_thread_ && upload_thread_->joinable()) {
        LOGD("DataPointCloudHandle::~DataPointCloudHandle: waiting for upload thread to finish");
        upload_thread_->join();
        LOGD("DataPointCloudHandle::~DataPointCloudHandle: upload thread finished");
    }
}

void DataPointCloudHandle::OnInit() {}

void DataPointCloudHandle::StartUploadThread() {
    std::lock_guard<std::mutex> lock(upload_mutex_);
    
    if (thread_running_status_ == false) {
        LOGD("DataPointCloudHandle::StartUploadThread: starting upload thread");
        
        // 如果之前的线程还在运行，先等待它结束
        if (upload_thread_ && upload_thread_->joinable()) {
            LOGW("DataPointCloudHandle::StartUploadThread: previous thread still running, waiting...");
            upload_thread_->join();
        }
        
        thread_running_status_ = true;
        upload_thread_ = std::make_unique<std::thread>(&DataPointCloudHandle::UploadThread, this);
    }
}

void DataPointCloudHandle::StopUploadThread() {
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if (thread_running_status_ == true) {
        thread_running_status_ = false;
        LOGD("DataPointCloudHandle::StopUploadThread: stopping upload thread");
    }
}

void DataPointCloudHandle::UploadThread() {
    LOGI("DataPointCloudHandle::UploadThread: Start");
    
    // 检查是否需要上传数据点
    if (!FileParamInfo::need_upload_data_point()) {
        LOGD("DataPointCloudHandle::UploadThread: no need to upload data point");
        thread_running_status_ = false;
        return;
    }
    
    std::string file_path = TRACK_POINTS_PATH;
    
    // 检查文件是否存在
    if (!FileUtils::FileExist(file_path)) {
        LOGW("DataPointCloudHandle::UploadThread: file not exist: %s", file_path.c_str());
        thread_running_status_ = false;
        return;
    }
    
    // 检查文件大小
    int64_t file_size = FileUtils::GetFileSize(file_path);
    if (file_size <= 0) {
        LOGW("DataPointCloudHandle::UploadThread: file size is 0: %s", file_path.c_str());
        thread_running_status_ = false;
        return;
    }
    
    // 执行上传（循环重试直到成功或线程被停止）
    while (thread_running_status_) {
        LOGI("DataPointCloudHandle::UploadThread: start upload, file: %s, size: %lld", file_path.c_str(), file_size);
        
        if (UploadDataPoint(file_path)) {
            LOGI("DataPointCloudHandle::UploadThread: upload success, file: %s", file_path.c_str());
            FileParamInfo::need_upload_data_point = false;
            break;
        }

        SleepMs(1000);
    }
    
    thread_running_status_ = false;
    LOGI("DataPointCloudHandle::UploadThread: End");
}

bool DataPointCloudHandle::UploadDataPoint(const std::string& file_path) {
    // 检查文件是否存在
    if (!FileUtils::FileExist(file_path)) {
        LOGW("DataPointCloudHandle::UploadDataPoint: file not exist: %s", file_path.c_str());
        return false;
    }

    // 检查文件大小
    int64_t file_size = FileUtils::GetFileSize(file_path);
    if (file_size <= 0) {
        LOGW("DataPointCloudHandle::UploadDataPoint: file size is 0: %s", file_path.c_str());
        return false;
    }

    // 构建上传参数
    std::string upload_param;
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_req;
        upload_req.category = "device";
        upload_req.sub_category = "data_point";
        
        upload_req.file_name = "data_point_collection.json";
        upload_req.file_type = S3_FILE_TYPE_DATA_POINT;
        upload_param = nlohmann::json(upload_req).dump();
    } else {
        LOGW("DataPointCloudHandle::UploadDataPoint: unsupported platform type");
        return false;
    }

    // 执行上传
    LOGI("DataPointCloudHandle::UploadDataPoint: start upload, file: %s, size: %lld", file_path.c_str(), file_size);
    bool result = upload_inf_ptr_->StartUpload(upload_param, file_path, 0);
    
    LOGI("DataPointCloudHandle::UploadDataPoint: upload result: %d, file: %s", result, file_path.c_str());
    
    return result;
}

