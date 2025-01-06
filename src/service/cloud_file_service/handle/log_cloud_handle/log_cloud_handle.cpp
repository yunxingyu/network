#include "log_cloud_handle.h"
#include "date_time.h"
#include "dev_param_info.h"
#include "file_utils.h"
#include "ld_log.h"
#include "log_data_defined.h"
#include <filesystem>
#include <future>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

LogCloudHandle::LogCloudHandle() {
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
}

void LogCloudHandle::OnInit() {
}

void LogCloudHandle::StartUploadThread() {
    std::lock_guard<std::mutex> lock(log_mutex_);
    if (thread_status_ == false) {
        LOGD("start LogUploadThread------------------------");
        thread_status_ = true;
        std::thread(&LogCloudHandle::UploadThread, this).detach();
    }
}

void LogCloudHandle::StopUploadThread() {
    std::lock_guard<std::mutex> lock(log_mutex_);
    if (thread_status_) {
        LOGD("stop LogUploadThread------------------------");
        thread_status_ = false;
    }
}

void LogCloudHandle::UploadThread() {
    LOGE("start LogUploadThread------------------------");
    // std::string log_root_dir = DEVICE_TEXT_LOG_FILE_PATH;
    // std::string closed_data_root_dir = CLOSED_LOOP_FILE_DIR;
    std::string drc_root_dir = DRC_FILE_DIR;

    while (thread_status_) {

        SendAllFile(TXT_LOG_TYPE);
        if (thread_status_ == false) {
            break;
        }

        SendAllFile(CORE_DUMP_TYPE);
        if (thread_status_ == false) {
            break;
        }

        SendAllFile(SYSTEM_CORE_DUMP_TYPE);
        if (thread_status_ == false) {
            break;
        }

        SendAllFile(RTK_LOG_TYPE);
        if (thread_status_ == false) {
            break;
        }

        SendAllFile(IMAGE_LOG_TYPE);
        if (thread_status_ == false) {
            break;
        }

        if (DevParamInfo::drc_switch() == 1) {
            SendOneFile(DRC_LOG_TYPE);
            if (thread_status_ == false) {
                break;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }

    LOGD("LogUploadThread finish------------------------");
}

void LogCloudHandle::SendAllFile(int file_type) {
    std::string root_dir = "";
    switch (file_type)
    {
    case TXT_LOG_TYPE:
        root_dir = DEVICE_TEXT_LOG_FILE_PATH;
        break;
    case IMAGE_LOG_TYPE:
        root_dir = CLOSED_LOOP_FILE_DIR;
        break;
    default:
        break;
    }
    if (root_dir == "") {
        return;
    }
    std::vector<std::string> file;
    FileUtils::GetRegFileListWaitoutDots(root_dir, file);

    std::string upload_file_path;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
#endif

    int cnt = file.size();
    if (cnt < 2) {
        return;
    }

    for (int i = 0; i < cnt; i++) {
        if (thread_status_ == false) {
            break;
        }
        upload_file_path = root_dir + "/" + file.at(i);
        std::string err_msg;
        if (GetUploadLogInfo(file_type, root_dir, file.at(i), upload_req, err_msg) == false) {
            continue;
        }

        std::string upload_param = nlohmann::json(upload_req).dump();
        if (UploadDataToCloud(upload_param, upload_file_path) == 0) {
            FileUtils::RemoveFile(upload_file_path);
            LOGD("upload log file %s success", upload_req.file_name.c_str());
        } else {
            LOGD("upload log file %s fail", upload_req.file_name.c_str());
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
}

void LogCloudHandle::SendOneFile(int file_type) {
    std::string root_dir = "";
    switch (file_type)
    {
    case DRC_LOG_TYPE:
        root_dir = DRC_FILE_DIR;
        break;
    default:
        break;
    }
    if (root_dir == "") {
        return;
    }
    std::vector<std::string> file;
    FileUtils::GetRegFileListWaitoutDots(root_dir, file);

    int cnt = file.size();
    if (cnt < 2) {
        return;
    }

    std::string err_msg;
    std::string upload_file_path;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
#endif

    for (int index = 0; index < cnt; index++) {
        upload_file_path = root_dir + "/" + file.at(index);
        LOGW("upload_file_path:%s", upload_file_path.c_str());
        if (GetUploadLogInfo(DRC_LOG_TYPE, root_dir, file.at(index), upload_req, err_msg) == false) {
            continue;
        }

        std::string upload_param = nlohmann::json(upload_req).dump();
        if (UploadDataToCloud(upload_param, upload_file_path) == 0) {
            FileUtils::RemoveFile(upload_file_path);
            LOGD("upload log file %s success. upload_param:[%s]", upload_req.file_name.c_str(), upload_param.c_str());
            break;
        } else {
            LOGE("upload log file %s fail. upload_param:[%s]", upload_req.file_name.c_str(), upload_param.c_str());
        }
    }
}

int LogCloudHandle::UploadDataToCloud(const std::string &upload_param, const std::string &file_path) {
    bool upload_result = false; // 上传结果

    if (!upload_inf_ptr_->StartUpload(upload_param, file_path)) {
        LOGE("LogCloudHandle::UploadDataToCloud start fail");
    }

    while (thread_status_) {
        if (upload_inf_ptr_->IsUploadFinished(upload_result)) {
            if (upload_result) {
                LOGD("LogCloudHandle::UploadDataToCloud Success");
                return 0;
            } else {
                LOGD("LogCloudHandle::UploadDataToCloud Fail");
                return -1;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    if (thread_status_ == false) {
        upload_inf_ptr_->StopUpload();
        LOGI("upload map remote forbid path is fail, by other stop thread");
        return -1;
    }

    return -1;
}

bool LogCloudHandle::GetUploadLogInfo(int file_type, const std::string &root_dir, const std::string &filename, S3Protocol::UploadFileRequest &upload_request, std::string &err_msg) {
    std::string file_path = root_dir + "/" + filename;
    fs::path path(file_path);
    if (fs::exists(file_path) == false || fs::is_regular_file(file_path) == false) {
        err_msg = "file not exist or not a regular file";
        return false;
    }

    std::string file_extension = path.extension().string();
    if (file_extension != ".zip") {
        err_msg = "file is not a zip file";
        return false;
    }

    char name_[256] = {0};
    uint64_t now = GetSystemTick();
    struct tm *t = GetSystemLocalTime(now);
    std::string system_version = DevParamInfo::fw_version.system_version;
    if (file_type == TXT_LOG_TYPE) {
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/txt_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "device";
    } else if (file_type == IMAGE_LOG_TYPE) {
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "picture";
    } else if (file_type == DRC_LOG_TYPE) {
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/drc_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "device";
    } else {
        return false;
    }

    upload_request.category = "log";
    upload_request.file_name = name_;

    return true;
}