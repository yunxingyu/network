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
    log_writer_ptr_ = std::make_shared<LogWriter>();
    closed_data_writer_ptr_ = std::make_shared<ClosedDataWriter>();
}

void LogCloudHandle::OnInit() {
    log_writer_ptr_->OnInit();
    closed_data_writer_ptr_->OnInit();

    std::thread(&LogCloudHandle::WriteThread, this).detach();
}

void LogCloudHandle::StartUploadThread() {
    std::lock_guard<std::mutex> lock(log_mutex_);
    if (stop_thread_ == true) {
        LOGD("start LogUploadThread------------------------");
        stop_thread_ = false;
        std::thread(&LogCloudHandle::UploadThread, this).detach();
    }
}

void LogCloudHandle::StopUploadThread() {
    std::lock_guard<std::mutex> lock(log_mutex_);
    if (stop_thread_ == false) {
        LOGD("stop LogUploadThread------------------------");
        stop_thread_ = true;
    }
}

void LogCloudHandle::UploadThread() {
    LOGE("start LogUploadThread------------------------");
    std::string log_root_dir = DEVICE_TEXT_LOG_FILE_PATH;
    std::string closed_data_root_dir = CLOSED_LOOP_FILE_DIR;
    std::string drc_root_dir = DRC_FILE_DIR;

    while (stop_thread_ == false) {

        SendAllFile(TXT_LOG_TYPE, log_root_dir);
        if (stop_thread_ == true) {
            break;
        }

        SendAllFile(IMAGE_LOG_TYPE, closed_data_root_dir);
        if (stop_thread_ == true) {
            break;
        }

        if (DevParamInfo::drc_switch() == 1) {
            SendOneFile(drc_root_dir);
            if (stop_thread_ == true) {
                break;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }

    LOGD("LogUploadThread finish------------------------");
}

void LogCloudHandle::WriteThread() {
    LOGE("start LogWriteThread------------------------");
    int32_t last_write_log_file_time = GetCurrentTickMs();
    int32_t last_write_closed_loop_data_time = GetCurrentTickMs();
    while (!stop_write_thread_) {
        if (GetCurrentTickMs() - last_write_log_file_time > 1000) {
            log_writer_ptr_->WriteLogData();
            last_write_log_file_time = GetCurrentTickMs();
        }

        if (GetCurrentTickMs() - last_write_closed_loop_data_time > 1000) {
            closed_data_writer_ptr_->WriteClosedData();
            last_write_closed_loop_data_time = GetCurrentTickMs();
        }
        // 写日志
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

void LogCloudHandle::SendAllFile(int file_type, const std::string &root_dir) {
    std::vector<std::string> file;
    FileUtils::GetRegFileListWaitoutDots(root_dir, file);

    std::string upload_file_path;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
#endif

    int cnt = file.size();
    for (int i = 0; i < cnt; i++) {
        if (stop_thread_ == true) {
            break;
        }
        upload_file_path = root_dir + "/" + file.at(i);
        std::string err_msg;
        if (!GetUploadLogInfo(file_type, root_dir, file.at(i), upload_req, err_msg)) {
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

void LogCloudHandle::SendOneFile(const std::string &root_dir) {
    std::vector<std::string> file;
    FileUtils::GetRegFileListWaitoutDots(root_dir, file);

    int cnt = file.size();
    std::string err_msg;
    std::string upload_file_path;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
#endif

    if (cnt >= 2) {
        // 获取可用文件
        for (int index = 0; index < cnt; index++) {

            upload_file_path = root_dir + "/" + file.at(index);
            if (!GetUploadLogInfo(DRC_LOG_TYPE, root_dir, file.at(index), upload_req, err_msg)) {
                LOGE("upload log file %s error: %s", file.at(index).c_str(), err_msg.c_str());
                index++;
                if (index == cnt) {
                    break;
                }
                continue;
            }
        }

        std::string upload_param = nlohmann::json(upload_req).dump();
        if (UploadDataToCloud(upload_param, upload_file_path) == 0) {
            FileUtils::RemoveFile(upload_file_path);
            LOGD("upload log file %s success. upload_param:[%s]", upload_req.file_name.c_str(), upload_param.c_str());
        } else {
            LOGE("upload log file %s fail. upload_param:[%s]", upload_req.file_name.c_str(), upload_param.c_str());
        }
    } else {
        // LOGE("drc file count is %d", cnt);
    }
}

int LogCloudHandle::UploadDataToCloud(const std::string &upload_param, const std::string &file_path) {
    bool upload_result = false; // 上传结果

    if (!upload_inf_ptr_->StartUpload(upload_param, file_path)) {
        LOGE("LogCloudHandle::UploadDataToCloud start fail");
    }

    while (!stop_thread_) {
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

    if (stop_thread_) {
        upload_inf_ptr_->StopUpload();
        LOGI("upload map remote forbid path is fail, by other stop thread");
        return -1;
    }

    return -1;
}

bool LogCloudHandle::GetUploadLogInfo(int file_type, const std::string &root_dir, const std::string &filename, S3Protocol::UploadFileRequest &upload_request, std::string &err_msg) {
    std::string file_path = root_dir + "/" + filename;
    fs::path path(file_path);
    if (!fs::exists(file_path) || !fs::is_regular_file(file_path)) {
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
        // 文本
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/txt_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "device";
    } else if (file_type == IMAGE_LOG_TYPE) {
        // 图像
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "picture";
    } else if (file_type == DRC_LOG_TYPE) {
        // drc
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/drc_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "device";
    }
    else {
        LOGE("GetUploadLogInfo() file_type error:%d", (int)file_type);
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/txt_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
    }
    upload_request.category = "log";
    upload_request.file_name = name_;

    return true;
}