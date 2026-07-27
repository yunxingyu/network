#include "rtk_cloud_handle.h"
#include "file_utils.h"
#include "ld_log.h"
#include "platform_type.h"
#include "model_manager.h"
#include "machine_info.h"
#include "date_time.h"
#include "default_config.h"
#include "file_param_info.h"
#include <nlohmann/json.hpp>
#include "rtk_manager.h"

RtkCloudHandle::RtkCloudHandle() : 
    upload_inf_ptr_(std::make_shared<CloudUploadInf>()), 
    upload_obj_(ModelManager::Instance()->CreateCloudStorageModel()) {
    LOGW("RtkCloudHandle: upload_obj_:%p", upload_obj_.get());
}

RtkCloudHandle::~RtkCloudHandle() {
    thread_running_status_ = false;

    // 使用 future 的 wait_for 方法，支持超时等待
    if (upload_future_.valid()) {
        LOGD("RtkCloudHandle::~RtkCloudHandle: waiting for upload thread to finish");
        
        auto status = upload_future_.wait_for(std::chrono::milliseconds(5000));
        if (status == std::future_status::ready) {
            try {
                upload_future_.get();  // 获取结果，清理资源
                LOGD("RtkCloudHandle::~RtkCloudHandle: upload thread finished");
            } catch (...) {
                LOGE("RtkCloudHandle::~RtkCloudHandle: exception in upload thread");
            }
        }
    }
}

void RtkCloudHandle::OnInit() {}

void RtkCloudHandle::StartRtkUploadThread() {
    std::lock_guard<std::mutex> lock(upload_mutex_);
    
    if (thread_running_status_ == false) {
        LOGD("RtkCloudHandle::StartRtkUploadThread: starting upload thread");
        
        // 如果之前的线程还在运行，先等待它结束（带超时）
        if (upload_future_.valid()) {
            LOGW("RtkCloudHandle::StartRtkUploadThread: previous thread still running, waiting...");
            
            // 设置停止标志
            thread_running_status_ = false;
            
            // 使用 future 的 wait_for 方法，支持超时等待
            auto status = upload_future_.wait_for(std::chrono::milliseconds(3000));
            if (status == std::future_status::ready) {
                try {
                    upload_future_.get();  // 获取结果，清理资源
                    LOGD("RtkCloudHandle::StartRtkUploadThread: previous thread finished");
                } catch (...) {
                    LOGE("RtkCloudHandle::StartRtkUploadThread: exception in previous thread");
                }
            } else {
                LOGE("RtkCloudHandle::StartRtkUploadThread: previous thread timeout, starting new thread anyway");
                // 超时后继续启动新线程（旧线程可能仍在运行，但会被新线程标志覆盖）
            }
        }
        
        thread_running_status_ = true;
        // 使用 std::async 启动线程，返回 future 对象用于管理
        upload_future_ = std::async(std::launch::async, &RtkCloudHandle::RtkUploadThread, this);
    }
}

void RtkCloudHandle::StopRtkUploadThread() {
    std::lock_guard<std::mutex> lock(upload_mutex_);
    if (thread_running_status_ == true) {
        thread_running_status_ = false;
        LOGD("RtkCloudHandle::StopRtkUploadThread: stopping upload thread");
    }
}

void RtkCloudHandle::RtkUploadThread() {
    LOGI("RtkCloudHandle::RtkUploadThread: Start");
    
    // 检查是否需要上传数据点
    if (FileParamInfo::rtk_state() != UPLOAD_IN_PROGRESS) {
        LOGD("RtkCloudHandle::RtkUploadThread: rtk state is not in progress");
        thread_running_status_ = false;
        return;
    }
    
    std::string file_path = RTK_TAR_FILE_PATH;
    
    // 检查文件是否存在
    if (!FileUtils::FileExist(file_path)) {
        LOGW("RtkCloudHandle::RtkUploadThread: file not exist: %s", file_path.c_str());
        thread_running_status_ = false;
        return;
    }
    
    // 检查文件大小
    int64_t file_size = FileUtils::GetFileSize(file_path);
    if (file_size <= 0) {
        LOGW("RtkCloudHandle::RtkUploadThread: file size is 0: %s", file_path.c_str());
        thread_running_status_ = false;
        return;
    }
    
    // 执行上传（循环重试直到成功或线程被停止）
    while (thread_running_status_) {
        LOGI("RtkCloudHandle::RtkUploadThread: start upload, file: %s, size: %lld", file_path.c_str(), file_size);
        
        if (UploadRtk(file_path)) {
            LOGI("RtkCloudHandle::RtkUploadThread: upload success, file: %s", file_path.c_str());
            FileParamInfo::rtk_state = UPLOAD_SUCCESS;
            break;
        }

        SleepMs(1000);
    }
    
    thread_running_status_ = false;
    LOGI("RtkCloudHandle::RtkUploadThread: End");
}

bool RtkCloudHandle::UploadRtk(const std::string& file_path) {
    // 检查文件是否存在
    if (!FileUtils::FileExist(file_path)) {
        LOGW("RtkCloudHandle::UploadRtk: file not exist: %s", file_path.c_str());
        return false;
    }

    // 检查文件大小
    int64_t file_size = FileUtils::GetFileSize(file_path);
    if (file_size <= 0) {
        LOGW("RtkCloudHandle::UploadRtk: file size is 0: %s", file_path.c_str());
        return false;
    }

    // 构建上传参数
    std::string upload_param;
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_req;
        upload_req.category = "device";
        upload_req.sub_category = "rtk";
        upload_req.file_name = "rtk/rtk_manager_" + MachineInfo::dev_sn + ".tar.gz";
        upload_req.file_type = S3_FILE_TYPE_RTK;
        upload_req.auth_mode = S3Protocol::AUTH_MODE_STS;
        upload_param = nlohmann::json(upload_req).dump();
    } else {
        LOGW("RtkCloudHandle::UploadRtk: unsupported platform type");
        return false;
    }

    // 执行上传
    LOGI("RtkCloudHandle::UploadRtk: start upload, file: %s, size: %lld", file_path.c_str(), file_size);
    bool result = upload_inf_ptr_->StartUpload(upload_param, file_path, 0);
    
    LOGI("RtkCloudHandle::UploadRtk: upload result: %d, file: %s", result, file_path.c_str());
    
    return result;
}

