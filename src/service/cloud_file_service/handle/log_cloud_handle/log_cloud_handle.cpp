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
#include <system_error>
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

        // 等待后端指定文件上传结束（无论成败）再继续正常日志上传
        while (thread_status_ && specified_upload_active_.load()) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            LOGD("LogUploadThread: waiting for specified upload finish ...");
        }
        if (thread_status_ == false) {
            break;
        }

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

        // RTK 原始数据日志数据量大, 曾因流量问题关闭主动上传, 现恢复;
        // 与其他主动上传一样受 IsStartUploadLog() 的"仅WiFi出口"门槛约束, 4G在网时整线程停传。
        // 后端 upload_mp_data_file 指定上传(MapMpDataDir 走 rtks)不受该门槛限制。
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

// 判断文件是否已写入完成：两次采样（间隔 300ms）大小一致且非空则认为文件稳定，
// 避免上传线程在 monitor 进程 tar 压缩尚未结束时读到半成品 zip；
// 0 字节文件视为未稳定，防止把刚创建尚未写入的空文件上传成 0 字节对象
bool IsFileStable(const std::string &file_path, int sample_interval_ms = 300) {
    int size1 = FileUtils::GetFileSize(file_path);
    if (size1 <= 0) {
        return false; // 文件不存在、无法打开或为空
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(sample_interval_ms));
    int size2 = FileUtils::GetFileSize(file_path);
    if (size2 <= 0) {
        return false;
    }
    return size1 == size2;
}

// 文件大小为 0 且长时间未再写入，视为陈旧空文件（core_gzip 未及写入就失败等场景），
// 直接清理，避免残留空文件反复参与上传扫描
static bool IsFileEmptyStale(const std::string &file_path, int stale_sec = 60) {
    std::error_code ec;
    auto ftime = fs::last_write_time(file_path, ec);
    if (ec) {
        return false;
    }
    auto now = fs::file_time_type::clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - ftime).count();
    return elapsed > stale_sec;
}

// 判断文件是否已写入完成：两次采样（间隔 300ms）大小一致且非空则认为文件稳定，
// 避免上传线程在 monitor 进程 tar 压缩尚未结束时读到半成品 zip；
// 0 字节文件视为未稳定，防止把刚创建尚未写入的空文件上传成 0 字节对象
bool IsFileStable(const std::string &file_path, int sample_interval_ms = 300) {
    int size1 = FileUtils::GetFileSize(file_path);
    if (size1 <= 0) {
        return false; // 文件不存在、无法打开或为空
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(sample_interval_ms));
    int size2 = FileUtils::GetFileSize(file_path);
    if (size2 <= 0) {
        return false;
    }
    return size1 == size2;
}

// 文件大小为 0 且长时间未再写入，视为陈旧空文件（core_gzip 未及写入就失败等场景），
// 直接清理，避免残留空文件反复参与上传扫描
static bool IsFileEmptyStale(const std::string &file_path, int stale_sec = 60) {
    std::error_code ec;
    auto ftime = fs::last_write_time(file_path, ec);
    if (ec) {
        return false;
    }
    auto now = fs::file_time_type::clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - ftime).count();
    return elapsed > stale_sec;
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
        // 0 字节坏包（掉电/中断残留）先清理：放在 cnt<2 早退之前，
        // 否则目录里只剩一个坏包时永远不会被扫描、永远清不掉
        for (const auto &name : file) {
            std::string path = root_dir + "/" + name;
            if (FileUtils::GetFileSize(path) > 0) {
                continue;
            }
            std::string probe_err;
            S3Protocol::UploadFileRequest probe_req;
            // 只处理本类型可上传的文件（txt/rtk/image 仅 .zip），避免误删正在写的当前日志
            if (GetUploadLogInfo(file_type, root_dir, name, probe_req, probe_err) == false) {
                continue;
            }
            // coredump 保留原有策略：仅“长时间未写入”的陈旧空文件才删除
            if ((file_type == CORE_DUMP_TYPE || file_type == SYSTEM_CORE_DUMP_TYPE) && !IsFileEmptyStale(path)) {
                continue;
            }
            LOGW("empty log file, remove: %s", path.c_str());
            FileUtils::RemoveFile(path);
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

<<<<<<< HEAD
            // 0 字节文件：跳过上传；若是 coredump 且长时间未写入（陈旧空文件），直接清理，避免残留
            if (FileUtils::GetFileSize(upload_file_path) == 0) {
                if ((file_type == CORE_DUMP_TYPE || file_type == SYSTEM_CORE_DUMP_TYPE) && IsFileEmptyStale(upload_file_path)) {
                    LOGW("empty file too old, remove: %s", upload_file_path.c_str());
                    FileUtils::RemoveFile(upload_file_path);
                } else {
                    LOGW("file size is 0, skip this round: %s", upload_file_path.c_str());
=======
            // 0 字节文件：直接删除并跳过（与 DRC 一致）；coredump 保留“陈旧才删”，避免误删正在生成的空文件
            if (FileUtils::GetFileSize(upload_file_path) <= 0) {
                if ((file_type == CORE_DUMP_TYPE || file_type == SYSTEM_CORE_DUMP_TYPE) && !IsFileEmptyStale(upload_file_path)) {
                    LOGW("file size is 0, skip this round: %s", upload_file_path.c_str());
                } else {
                    LOGW("file size is 0, remove: %s", upload_file_path.c_str());
                    FileUtils::RemoveFile(upload_file_path);
>>>>>>> origin/Release/MGA
                }
                continue;
            }

            // 文件可能仍在压缩中（monitor 进程 tar 压缩未完成），跳过本次，等下一轮再传，避免上传半成品
            if (!IsFileStable(upload_file_path)) {
                LOGW("file still being written, skip this round: %s", upload_file_path.c_str());
                continue;
            }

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
    int skipped_cnt = 0;
    int failed_cnt = 0;

    LOGI("DRC_SENDONE_SCAN: dir=%s, total_files=%d", root_dir.c_str(), cnt);

    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_req; // 上传文件请求

        std::sort(file.begin(), file.end(), compareTimestamps);

        for (int index = 0; index < cnt; index++) {
            if (thread_status_ == false) {
                LOGW("DRC_SENDONE_STOPPED: thread stopped at index %d/%d", index, cnt);
                break;
            }

            upload_file_path = root_dir + "/" + file.at(index);
            if (GetUploadLogInfo(DRC_LOG_TYPE, root_dir, file.at(index), upload_req, err_msg) == false) {
                LOGE("DRC_SENDONE_SKIP: file=%s, reason=%s",
                     upload_file_path.c_str(), err_msg.c_str());
                skipped_cnt++;
                continue;
            }

            LOGI("DRC_SENDONE_UPLOADING: %s", upload_file_path.c_str());

            // 文件可能仍在压缩中（monitor 进程 tar 压缩未完成），跳过本次，等下一轮再传，避免上传半成品
            if (!IsFileStable(upload_file_path)) {
                LOGW("DRC_SENDONE_SKIP_UNSTABLE: file=%s", upload_file_path.c_str());
                skipped_cnt++;
                continue;
            }

<<<<<<< HEAD
=======
            LOGW("upload_file_path:%s", upload_file_path.c_str());

            // 0 字节坏包（掉电中断归档等）：及时删除，避免永久占用上传配额
            if (FileUtils::GetFileSize(upload_file_path) <= 0) {
                LOGW("DRC_SENDONE_EMPTY_REMOVE: %s", upload_file_path.c_str());
                FileUtils::RemoveFile(upload_file_path);
                continue;
            }

            // 文件可能仍在压缩中（monitor 进程 tar 压缩未完成），跳过本次，等下一轮再传，避免上传半成品
            if (!IsFileStable(upload_file_path)) {
                LOGW("DRC_SENDONE_SKIP_UNSTABLE: file=%s", upload_file_path.c_str());
                continue;
            }

>>>>>>> origin/Release/MGA
            std::string upload_param = nlohmann::json(upload_req).dump();
            if (upload_inf_ptr_->StartUpload(upload_param, upload_file_path)) {
                FileUtils::RemoveFile(upload_file_path);
                LOGI("DRC_SENDONE_DELETED_AFTER_UPLOAD: %s", upload_file_path.c_str());
                break;
            } else {
                LOGE("DRC_SENDONE_FAILED: %s", upload_req.file_name.c_str());
                failed_cnt++;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        }

        if (skipped_cnt > 0 || failed_cnt > 0) {
            LOGW("DRC_SENDONE_SUMMARY: dir=%s, total=%d, skipped=%d, upload_failed=%d",
                 root_dir.c_str(), cnt, skipped_cnt, failed_cnt);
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
    int skipped_cnt = 0;
    int failed_cnt = 0;

    LOGI("DRC_BACKUP_SENDONE_SCAN: dir=%s, total_files=%d", root_dir.c_str(), cnt);

    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_req; // 上传文件请求

        std::sort(file.begin(), file.end(), compareTimestamps);

        for (int index = 0; index < cnt; index++) {
            if (thread_status_ == false) {
                LOGW("DRC_BACKUP_SENDONE_STOPPED: thread stopped at index %d/%d", index, cnt);
                break;
            }

            upload_file_path = root_dir + "/" + file.at(index);

            // 检查 GetUploadLogInfo 返回值并记录错误信息
            if (GetUploadLogInfo(DRC_LOG_TYPE, root_dir, file.at(index), upload_req, err_msg) == false) {
                LOGE("DRC_BACKUP_SENDONE_SKIP: file=%s, reason=%s",
                     upload_file_path.c_str(), err_msg.c_str());
                skipped_cnt++;
                continue;
            }

            LOGI("DRC_BACKUP_SENDONE_UPLOADING: %s", upload_file_path.c_str());

            // 文件可能仍在压缩中（monitor 进程 tar 压缩未完成），跳过本次，等下一轮再传，避免上传半成品
            if (!IsFileStable(upload_file_path)) {
                LOGW("DRC_BACKUP_SENDONE_SKIP_UNSTABLE: file=%s", upload_file_path.c_str());
                skipped_cnt++;
                continue;
            }

<<<<<<< HEAD
=======
            LOGI("LogCloudHandle::SendBackupOneFile: start upload, file_path:%s, file_name:%s",
                 upload_file_path.c_str(), upload_req.file_name.c_str());

            // 0 字节坏包（掉电中断归档等）：及时删除，避免永久占用上传配额
            if (FileUtils::GetFileSize(upload_file_path) <= 0) {
                LOGW("DRC_BACKUP_SENDONE_EMPTY_REMOVE: %s", upload_file_path.c_str());
                FileUtils::RemoveFile(upload_file_path);
                continue;
            }

            // 文件可能仍在压缩中（monitor 进程 tar 压缩未完成），跳过本次，等下一轮再传，避免上传半成品
            if (!IsFileStable(upload_file_path)) {
                LOGW("DRC_BACKUP_SENDONE_SKIP_UNSTABLE: file=%s", upload_file_path.c_str());
                continue;
            }

>>>>>>> origin/Release/MGA
            std::string upload_param = nlohmann::json(upload_req).dump();

            if (upload_inf_ptr_->StartUpload(upload_param, upload_file_path)) {
                FileUtils::RemoveFile(upload_file_path);
                LOGI("DRC_BACKUP_SENDONE_DELETED_AFTER_UPLOAD: %s", upload_file_path.c_str());
            } else {
                LOGE("DRC_BACKUP_SENDONE_FAILED: %s", upload_req.file_name.c_str());
                failed_cnt++;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        }

        if (skipped_cnt > 0 || failed_cnt > 0) {
            LOGW("DRC_BACKUP_SENDONE_SUMMARY: dir=%s, total=%d, skipped=%d, upload_failed=%d",
                 root_dir.c_str(), cnt, skipped_cnt, failed_cnt);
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
        // 只上传 core_gzip 生成的 .core.gz（兼容历史 .zip），避免目录内临时/半成品文件被上传
        if (file_extension != ".gz" && file_extension != ".zip") {
            err_msg = "file is not a core.gz file";
            return false;
        }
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

void LogCloudHandle::SetSpecifiedUploadActive(bool active) {
    specified_upload_active_.store(active);
    LOGI("LogCloudHandle::SetSpecifiedUploadActive: %s", active ? "true" : "false");
}

bool LogCloudHandle::IsSpecifiedUploadCooldown() {
    uint64_t last = last_specified_accept_ms_.load();
    if (last == 0) {
        return false; // 从未执行过指定上传，不限制
    }
    return (GetSystemTickMs() - last) < 30000;
}

void LogCloudHandle::SetSpecifiedUploadAcceptedTime() {
    last_specified_accept_ms_.store(GetSystemTickMs());
    LOGI("LogCloudHandle::SetSpecifiedUploadAcceptedTime: 30s cooldown started");
}

int LogCloudHandle::MapMpDataDir(const std::string &protocol_dir, std::string &local_root) {
    local_root.clear();
    if (protocol_dir == "txt_log" || protocol_dir == "logs") {
        local_root = DEVICE_TEXT_LOG_FILE_PATH;
        return TXT_LOG_TYPE;
    }
    if (protocol_dir == "rtk_log" || protocol_dir == "rtks") {
        local_root = DEVICE_RTK_LOG_FILE_DIR;
        return RTK_LOG_TYPE;
    }
    if (protocol_dir == "drc_log" || protocol_dir == "unsensitive_drcs") {
        local_root = DRC_FILE_DIR;
        return DRC_LOG_TYPE;
    }
    if (protocol_dir == "closed_loops") {
        local_root = CLOSED_LOOP_FILE_DIR;
        return IMAGE_LOG_TYPE;
    }
    if (protocol_dir == "coredump") {
        local_root = CORE_DUMP_FILE_DIR;
        return CORE_DUMP_TYPE;
    }
    return -1;
}

int LogCloudHandle::UploadSpecifiedFile(const std::string &rel_path, std::function<void(int)> progress_cb, std::string *s3_key) {
    // rel_path 形如 "txt_log/a.zip" 或 "rtk_log/c.zip"，相对 /mnt/UDISK/mp_data（协议名，映射到实际目录）
    size_t pos = rel_path.find('/');
    if (pos == std::string::npos || pos == 0 || pos == rel_path.size() - 1) {
        LOGE("UploadSpecifiedFile: invalid rel_path[%s]", rel_path.c_str());
        return -1;
    }
    std::string sub_dir = rel_path.substr(0, pos);
    std::string file_name = rel_path.substr(pos + 1);

    std::string root_dir;
    int file_type = MapMpDataDir(sub_dir, root_dir);
    if (file_type < 0) {
        LOGE("UploadSpecifiedFile: unknown sub_dir[%s]", sub_dir.c_str());
        return -1;
    }

    S3Protocol::UploadFileRequest upload_request;
    std::string err_msg;
    if (!GetUploadLogInfo(file_type, root_dir, file_name, upload_request, err_msg)) {
        LOGE("UploadSpecifiedFile: GetUploadLogInfo fail, rel_path[%s], err[%s]", rel_path.c_str(), err_msg.c_str());
        return -1;
    }

    std::string upload_param = nlohmann::json(upload_request).dump();
    std::string file_path = root_dir + "/" + file_name;

    // 文件可能仍在压缩中（monitor 进程 tar 压缩未完成），跳过本次上传，
    // 避免上传半成品并被"成功即删"误删本地完好文件
    if (!IsFileStable(file_path)) {
        LOGW("UploadSpecifiedFile: file still being written, skip this round: %s", file_path.c_str());
        return -1;
    }

    LOGI("UploadSpecifiedFile: upload rel_path[%s] -> s3 key[%s]", rel_path.c_str(), upload_request.file_name.c_str());
    bool ok = upload_inf_ptr_->StartUpload(upload_param, file_path, 0, std::move(progress_cb), s3_key);
    if (ok) {
        LOGI("UploadSpecifiedFile: success, rel_path[%s]", rel_path.c_str());
        // 上传成功后删除本地文件，避免残留与重复上传
        if (FileUtils::RemoveFile(file_path)) {
            LOGI("UploadSpecifiedFile: deleted local file[%s]", file_path.c_str());
        } else {
            LOGW("UploadSpecifiedFile: remove local file[%s] fail", file_path.c_str());
        }
        return 0;
    }
    LOGE("UploadSpecifiedFile: fail, rel_path[%s]", rel_path.c_str());
    return -1;
}