#include "lidar_data_collection_cloud_handle.h"
#include "file_utils.h"          // FileUtils::CreateDir, RemoveDir, FileExist
#include "cloud_upload_inf.h"    // CloudUploadInf
#include "dev_param_info.h"      // DevParamInfo::fw_version.system_version
#include "shm_mod.h"             // ShmMod, MOD_ID_UI_BOARD_STATUS_FB
#include "connect_status.h"
#include "platform_type.h"
#include "s3_protocol_define.h"
#include "ld_log.h"
#include <sys/stat.h>
#include <nlohmann/json.hpp>
#include <cstdio>
#include <algorithm>
#include <chrono>

namespace fs = std::filesystem;

LidarDataCollectionCloudHandle& LidarDataCollectionCloudHandle::GetInstance() {
    static LidarDataCollectionCloudHandle instance;
    return instance;
}

LidarDataCollectionCloudHandle::LidarDataCollectionCloudHandle()
    : stop_(false), pending_(false) {
    upload_thread_ = std::thread(&LidarDataCollectionCloudHandle::UploadLoop, this);
}

LidarDataCollectionCloudHandle::~LidarDataCollectionCloudHandle() {
    stop_ = true;
    cv_.notify_one();
    if (upload_thread_.joinable()) {
        upload_thread_.join();
    }
}

void LidarDataCollectionCloudHandle::NotifyNewFile(const std::string& system_version,const std::string& base_dir) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        system_version_ = system_version;
        base_dir_       = base_dir;
        pending_ = true;
    }
    cv_.notify_one();
}

void LidarDataCollectionCloudHandle::UploadLoop() {
    while (!stop_) {
        std::string local_system_version;
        std::string local_base_dir;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            // 等待通知或10秒超时
            cv_.wait_for(lock, std::chrono::seconds(10), [this] { return pending_ || stop_; });
            if (stop_) break;
            // 如果是因为超时醒来，pending_ 可能为 false，此时我们主动进行一次上传尝试
            // 但为了不丢失通知，将 pending_ 视为 true 仅当真正有通知时
            local_system_version = system_version_;
            local_base_dir      = base_dir_;
            if (pending_) {
                pending_ = false;
                if (local_system_version.empty() || local_base_dir.empty()) 
                    LOGW("local_system_version[%s] local_base_dir[%s]",local_system_version.c_str(),local_base_dir.c_str());
            }
        }

        if (!local_system_version.empty() && !local_base_dir.empty()) {
            // 检查当前是否满足上传条件（WiFi已连接且平台为AWS IoT）
            bool is_aws = (ConnectedStatus::wifi_state() == 1 &&
                        PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT);
            if (is_aws) {
                UploadAllPendingFiles(local_base_dir, local_system_version);
            } else {
                LOGW("Not in AWS IoT, local_system_version[%s] base_dir_[%s] wifi_state[%d] AWS_IOT[%d]", 
                    local_system_version.c_str(),local_base_dir.c_str(),ConnectedStatus::wifi_state(),PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT ? 1 : 0);
                // 无需额外动作，循环会再次进入 wait_for，超时后重试
            }
        }
    }
}

bool LidarDataCollectionCloudHandle::TryUploadLidarFile(const std::string& local_path,
                                                    const std::string& remote_name,
                                                    const std::string& system_version,
                                                    struct tm* t) {
    if (t == nullptr) {
        LOGE("Invalid tm pointer");
        return false;
    }

    S3Protocol::UploadFileRequest upload_request;
    upload_request.sub_category = "device";
    upload_request.file_type = "lidar_data_collection";
    upload_request.category = "log";
    upload_request.auth_mode = S3Protocol::AUTH_MODE_STS;

    char remote_path[512] = {0}; // 文件名长度不会超出512 bytes；
    snprintf(remote_path, sizeof(remote_path), "%s/%02d%02d%02d/lidar_data_collection/%s",
             system_version.c_str(),
             t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
             remote_name.c_str());
    upload_request.file_name = remote_path;

    std::string upload_param = nlohmann::json(upload_request).dump();
    auto upload_inf_ptr = std::make_shared<CloudUploadInf>();
    if (upload_inf_ptr->StartUpload(upload_param, local_path)) {
        LOGD("Upload success: %s -> %s", local_path.c_str(), remote_path);
        return true;
    } else {
        LOGE("Upload failed: %s", local_path.c_str());
        return false;
    }
}

void LidarDataCollectionCloudHandle::UploadAllPendingFiles(const std::string& dir_path,
                                                           const std::string& system_version) {
    std::lock_guard<std::mutex> lock(mtx_);
    if (!fs::exists(dir_path) || !fs::is_directory(dir_path)) {
        LOGW("%s exists [%d] is_directory [%d]",
             dir_path.c_str(), fs::exists(dir_path), fs::is_directory(dir_path));
        return;
    }

    std::vector<fs::path> pending_files;
    try {
        for (const auto& entry : fs::directory_iterator(dir_path)) {
            if (entry.is_regular_file() &&
                entry.path().extension() == ".gz" &&
                entry.path().stem().extension() == ".zip") {
                pending_files.push_back(entry.path());
            }
        }
    } catch (const fs::filesystem_error& e) {
        LOGE("Directory iteration failed: %s", e.what());
        return;
    }

    // 按修改时间排序，先上传旧的
    std::sort(pending_files.begin(), pending_files.end(),
        [](const fs::path& a, const fs::path& b) {
            try {
                return fs::last_write_time(a) < fs::last_write_time(b);
            } catch (...) {
                LOGE("std::sort failed!!! a[%s] b[%s]",a.string().c_str(),b.string().c_str());
                return a < b; // fallback
            }
        });

    time_t now = time(nullptr);

    for (const auto& file_path : pending_files) {
        // 检查文件是否过期（使用 stat）
        bool is_expired = false;
        struct stat st;
        if (stat(file_path.c_str(), &st) == 0) {
            double age_days = difftime(now, st.st_mtime) / (24 * 3600);
            if (age_days >= MAX_FILE_RETENTION_DAYS) {
                is_expired = true;
            }
        } else {
            is_expired = true; // 文件异常，直接删除
            LOGW("Failed to stat %s", file_path.c_str());
        }

        std::error_code ec;
        if (is_expired) {
            if (fs::remove(file_path, ec)) {
                LOGW("Removed expired file (age >= %d days): %s", MAX_FILE_RETENTION_DAYS, file_path.c_str());
            } else {
                LOGE("Failed to remove expired file %s: %s", file_path.c_str(), ec.message().c_str());
            }
            continue;
        }

        // 2. 正常上传
        std::string local_name = file_path.filename().string();
        struct tm tm_buf = {};
        bool parse_ok = false;
        std::string basename = file_path.stem().stem().string();
        if (basename.size() >= 15 && basename[6] == '_' && basename[15] == '_') {
            int year, month, day, hour, min, sec;
            if (sscanf(basename.c_str(), "%02d%02d%02d_%02d%02d%02d",
                       &year, &month, &day, &hour, &min, &sec) == 6) {
                tm_buf.tm_year = year + 2000 - 1900;
                tm_buf.tm_mon = month - 1;
                tm_buf.tm_mday = day;
                tm_buf.tm_hour = hour;
                tm_buf.tm_min = min;
                tm_buf.tm_sec = sec;
                parse_ok = true;
            }
        }
        if (!parse_ok) {
            std::time_t now = std::time(nullptr);
            tm_buf = *localtime(&now);
        }

        if (TryUploadLidarFile(file_path.string(), local_name, system_version, &tm_buf)) {
            if (!fs::remove(file_path, ec)) {
                LOGW("Failed to remove uploaded file %s: %s", file_path.c_str(), ec.message().c_str());
            } else {
                LOGD("Removed uploaded file: %s", file_path.c_str());
            }
        } else {
            LOGW("Failed to upload pending file: %s, will retry later", file_path.c_str());
        }
    }
}

void LidarDataCollectionCloudHandle::HandleLidarDataCollection(const std::string& system_version,const std::string& base_dir) {  
    // 通知上传线程有新文件生成
    NotifyNewFile(system_version,base_dir);
}