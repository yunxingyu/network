#include "log_cloud_handle.h"
#include "date_time.h"
#include "dev_param_info.h"
#include "file_utils.h"
#include "ld_log.h"
#include "log_data_defined.h"
#include "machine_info.h"
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <future>
#include <nlohmann/json.hpp>
#include "platform_type.h"
#include "default_config.h"

namespace fs = std::filesystem;

namespace {
// pstore 中 ramoops 内核 console 快照的文件名特征：console-ramoops-0 / dmesg-ramoops-0 / pmsg-ramoops-0 等
constexpr char PSTORE_KMSG_TAG[] = "-ramoops";
// 系统时间早于该年份视为尚未对时（RTC 掉电后系统时间从 2000-01-01 开始）
constexpr int TIME_SYNC_MIN_YEAR = 2024;
// 未对时时最多等待 10 分钟，超时后仍按现有时间上传，避免无 NTP 环境下 pstore 快照永久滞留
constexpr uint64_t PSTORE_UPLOAD_MAX_WAIT_US = 10ULL * 60 * 1000 * 1000;

bool IsSystemTimeSynced() {
    time_t now_sec = static_cast<time_t>(GetSystemTick() / 1000000);
    struct tm local_tm {};
    if (localtime_r(&now_sec, &local_tm) == nullptr) {
        return false;
    }
    return (local_tm.tm_year + 1900) >= TIME_SYNC_MIN_YEAR;
}
}  // namespace

LogCloudHandle::LogCloudHandle() : upload_inf_ptr_(std::make_shared<CloudUploadInf>()) {}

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
    LOGD("start LogUploadThread------------------------");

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

        SendBackupOneFile(DRC_LOG_TYPE);
        if (thread_status_ == false) {
            break;
        }

        SendOneFile(DRC_LOG_TYPE);
        if (thread_status_ == false) {
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }

    LOGD("LogUploadThread finish------------------------");
}

// 取文件名中的时间戳 "20240815102729"；pstore 等目录的文件名（如 ftrace）可能不足 15 字符，
// 直接 substr 会抛 out_of_range，这里按可用长度截取
static std::string MakeTimestampKey(const std::string& filename) {
    std::string key = filename.substr(0, std::min<size_t>(8, filename.size()));
    if (filename.size() > 9) {
        key += filename.substr(9, std::min<size_t>(6, filename.size() - 9));
    }
    return key;
}

bool compareTimestamps(const std::string& filename1, const std::string& filename2) {
    return MakeTimestampKey(filename1) < MakeTimestampKey(filename2);
}

void LogCloudHandle::SendAllFile(int file_type) {
    // pstore 快照等系统对时完成后再上传：开机初期 RTC 还是 2000-01-01，此时上传会生成
    // 20000101 目录并反复发起无效的 STS/上传请求；长时间对时失败则兜底按现有时间上传
    if (file_type == SYSTEM_CORE_DUMP_TYPE && !IsSystemTimeSynced() && Now() < PSTORE_UPLOAD_MAX_WAIT_US) {
        return;
    }

    std::string root_dir = "";
    switch (file_type)
    {
    case TXT_LOG_TYPE:
        root_dir = DEVICE_TEXT_LOG_FILE_PATH;
        break;
    case IMAGE_LOG_TYPE:
        root_dir = CLOSED_LOOP_FILE_DIR;
        break;
    case RTK_LOG_TYPE:
        root_dir = DEVICE_RTK_LOG_FILE_DIR;
        break;
    case CORE_DUMP_TYPE:
        root_dir = CORE_DUMP_FILE_DIR;
        break;
    case SYSTEM_CORE_DUMP_TYPE:
        root_dir = SYSTEM_CORE_DUMP_FILE_DIR;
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

    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_req; // 上传文件请求

        int cnt = file.size();
        if (cnt < 1) {
            return;
        }
        if (cnt < 2 && (file_type == TXT_LOG_TYPE || file_type == IMAGE_LOG_TYPE || file_type == RTK_LOG_TYPE)) {
            return;
        }
        std::sort(file.begin(), file.end(), compareTimestamps);

        for (int i = 0; i < cnt; i++) {
            if (thread_status_ == false) {
                break;
            }
            upload_file_path = root_dir + "/" + file.at(i);
            std::string err_msg;
            if (GetUploadLogInfo(file_type, root_dir, file.at(i), upload_req, err_msg) == false) {
                continue;
            }
            LOGW("upload_file_path:%s", upload_file_path.c_str());

            std::string upload_param = nlohmann::json(upload_req).dump();
            if (upload_inf_ptr_->StartUpload(upload_param, upload_file_path)) {
                FileUtils::RemoveFile(upload_file_path);
                LOGD("upload log file %s success", upload_req.file_name.c_str());
            } else {
                LOGD("upload log file %s fail", upload_req.file_name.c_str());
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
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
    if (cnt < 1) {
        return;
    }

    std::string err_msg;
    std::string upload_file_path;

    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_req; // 上传文件请求

        std::sort(file.begin(), file.end(), compareTimestamps);

        for (int index = 0; index < cnt; index++) {
            upload_file_path = root_dir + "/" + file.at(index);
            if (GetUploadLogInfo(DRC_LOG_TYPE, root_dir, file.at(index), upload_req, err_msg) == false) {
                continue;
            }

            LOGW("upload_file_path:%s", upload_file_path.c_str());
            std::string upload_param = nlohmann::json(upload_req).dump();
            if (upload_inf_ptr_->StartUpload(upload_param, upload_file_path)) {
                FileUtils::RemoveFile(upload_file_path);
                LOGD("upload log file %s success. upload_param:[%s]", upload_req.file_name.c_str(), upload_param.c_str());
                break;
            } else {
                LOGE("upload log file %s fail. upload_param:[%s]", upload_req.file_name.c_str(), upload_param.c_str());
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        }
    }
}

void LogCloudHandle::SendBackupOneFile(int file_type) {
    std::string root_dir = "";
    switch (file_type)
    {
    case DRC_LOG_TYPE:
        root_dir = UNSENSITIVE_BACKUP_DRC_FILE_DIR;
        break;
    default:
        break;
    }
    
    // 检查 root_dir 是否为空（包括常量可能为空的情况）
    if (root_dir.empty()) {
        LOGE("LogCloudHandle::SendBackupOneFile: root_dir is empty, file_type:%d", file_type);
        return;
    }
    
    std::vector<std::string> file;
    FileUtils::GetRegFileListWaitoutDots(root_dir, file);

    int cnt = file.size();
    if (cnt < 1) {
        return;
    }

    std::string err_msg;
    std::string upload_file_path;

    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_req; // 上传文件请求

        std::sort(file.begin(), file.end(), compareTimestamps);

        for (int index = 0; index < cnt; index++) {
            if (thread_status_ == false) {
                break;
            }
            
            upload_file_path = root_dir + "/" + file.at(index);
            
            // 检查 GetUploadLogInfo 返回值并记录错误信息
            if (GetUploadLogInfo(DRC_LOG_TYPE, root_dir, file.at(index), upload_req, err_msg) == false) {
                LOGE("LogCloudHandle::SendBackupOneFile: GetUploadLogInfo failed, file:%s, error:%s", 
                     upload_file_path.c_str(), err_msg.c_str());
                continue;
            }

            LOGI("LogCloudHandle::SendBackupOneFile: start upload, file_path:%s, file_name:%s", 
                 upload_file_path.c_str(), upload_req.file_name.c_str());
            
            std::string upload_param = nlohmann::json(upload_req).dump();
            
            if (upload_inf_ptr_->StartUpload(upload_param, upload_file_path)) {
                FileUtils::RemoveFile(upload_file_path);
                LOGI("LogCloudHandle::SendBackupOneFile: upload success, file_name:%s, upload_param:%s", 
                     upload_req.file_name.c_str(), upload_param.c_str());
            } else {
                LOGE("LogCloudHandle::SendBackupOneFile: upload failed, file_name:%s, upload_param:%s", 
                     upload_req.file_name.c_str(), upload_param.c_str());
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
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
    if (file_extension != ".zip" && (file_type == TXT_LOG_TYPE || file_type == IMAGE_LOG_TYPE || file_type == DRC_LOG_TYPE || file_type == RTK_LOG_TYPE)) {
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
        upload_request.file_type = S3_FILE_TYPE_TXT_LOG;
    } else if (file_type == IMAGE_LOG_TYPE) {
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "picture";
        upload_request.file_type = S3_FILE_TYPE_IMAGE_LOG;
    } else if (file_type == DRC_LOG_TYPE) {
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/drc_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "device";
        upload_request.file_type = S3_FILE_TYPE_DRC_LOG;
    } else if (file_type == RTK_LOG_TYPE) {
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/rtk_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "device";
        upload_request.file_type = S3_FILE_TYPE_RTK_LOG;
    } else if (file_type == CORE_DUMP_TYPE) {
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/coredump_log/coredump_%s_%s_%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, 
                MachineInfo::dev_sn.c_str(), DevParamInfo::fw_version.system_version.c_str(), filename.c_str());
        upload_request.sub_category = "device";
        upload_request.file_type = S3_FILE_TYPE_CORE_DUMP;
    } else if (file_type == SYSTEM_CORE_DUMP_TYPE) {
        // /sys/fs/pstore 里除真实崩溃转储外，还有 ramoops 保存的“上一次启动会话”内核 console
        // （console-ramoops-0 等），它们不是 core dump，单独归档到 kmsg_log/ 并用 kmsg_ 前缀，
        // 避免在 coredump_log/ 里被当成崩溃文件处理
        bool is_kernel_msg = filename.find(PSTORE_KMSG_TAG) != std::string::npos;
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/%s/%s_%s_%s_%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                is_kernel_msg ? "kmsg_log" : "coredump_log", is_kernel_msg ? "kmsg" : "coredump",
                MachineInfo::dev_sn.c_str(), DevParamInfo::fw_version.system_version.c_str(), filename.c_str());
        upload_request.sub_category = "device";
        upload_request.file_type = S3_FILE_TYPE_SYS_CORE;
    } else {
        return false;
    }

    upload_request.category = "log";
    upload_request.file_name = name_;
    upload_request.auth_mode = S3Protocol::AUTH_MODE_STS;

    return true;
}