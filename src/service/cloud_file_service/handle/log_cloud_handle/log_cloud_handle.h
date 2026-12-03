#pragma once

#include "cloud_upload_inf.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

class LogCloudHandle {
public:
    LogCloudHandle();
    ~LogCloudHandle() {
        std::lock_guard<std::mutex> lock(log_mutex_);
        thread_status_ = true;
    }

    void OnInit();

    void StartUploadThread();

    void StopUploadThread();

    bool IsThreadRunning() { return thread_status_; }

    /**
     * @brief 指定文件上传中标志（后端 upload_mp_data_file 命令触发）
     * @param active true置位 false复位
     */
    void SetSpecifiedUploadActive(bool active);

    bool IsSpecifiedUploadActive() { return specified_upload_active_.load(); }

    /**
     * @brief 指定上传命令冷却检查：上一次执行后30秒内返回true（用于忽略高频命令）
     */
    bool IsSpecifiedUploadCooldown();

    /**
     * @brief 记录指定上传命令本次执行时间（开始30秒冷却）
     */
    void SetSpecifiedUploadAcceptedTime();

    /**
     * @brief 上传后端指定文件（相对 /mnt/UDISK/mp_data 的路径，如 logs/a.zip）
     * @param rel_path 相对路径
     * @param progress_cb 上传进度回调（百分比0~99），可为空
     * @param s3_key 输出参数（可为空）：上传成功后回填完整S3对象key
     * @return 0成功 -1失败
     */
    int UploadSpecifiedFile(const std::string &rel_path, std::function<void(int)> progress_cb, std::string *s3_key = nullptr);

    /**
     * @brief 协议目录名（如 txt_log）映射到本地根目录与文件类型
     * @param protocol_dir 协议目录名（txt_log/rtk_log/drc_log，兼容旧名 logs/rtks/unsensitive_drcs 等）
     * @param local_root 输出参数：本地根目录（如 /mnt/UDISK/mp_data/logs）
     * @return 文件类型（TXT_LOG_TYPE/...），未知目录返回 -1
     */
    static int MapMpDataDir(const std::string &protocol_dir, std::string &local_root);

private:
    void UploadThread();

    /**
     * @brief 日志上传
     * @param file_type 日志类型 0[文本] 1[图像] 2[drc]
     * @param root_dir
     */
    // void SendAllFile(int file_type, const std::string &root_dir);
    void SendAllFile(int file_type);

    /**
     * @brief 上传DRC数据，单次调用上传一个文件
     */
    void SendOneFile(int file_type);

    /**
     * @brief 上传备份DRC数据
     * 
     * @param file_type 
     */
    void SendBackupOneFile(int file_type);

    int UploadDataToCloud(const std::string &upload_param, const std::string &file_path);

    bool GetUploadLogInfo(int file_type, const std::string &root_dir, const std::string &filename, S3Protocol::UploadFileRequest &upload_request, std::string &err_msg);

private:
    std::atomic<bool> thread_status_                    {false};
    std::atomic<bool> specified_upload_active_          {false};    // 后端指定文件上传中标志
    std::atomic<uint64_t> last_specified_accept_ms_     {0};        // 上一次指定上传受理时刻(ms)，用于30秒冷却
    std::shared_ptr<CloudUploadInf> upload_inf_ptr_     {nullptr};

    std::mutex log_mutex_;
};
