#pragma once

#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <nlohmann/json.hpp>
#include "aws_s3_platform.h"
#include "platform_type.h"

enum class EU_PlatformType : std::uint8_t
{
    IOT_PLATFORM,    // IOT平台
    BLE_PLATFORM,    // 蓝牙平台
};

class StatusManagerService
{
private:
    StatusManagerService();
    
public:
    static StatusManagerService* Instance()
    {
        static StatusManagerService instance;
        return &instance;
    }

    ~StatusManagerService() {
        is_monitor_thread_running_ = false;
    }

    void OnInit();

    void StartMonitor();

    void ReqUpdateAllStatus();

    void ReqUpdateStatus(nlohmann::json root_json);
    
    /**
     * @brief 注册参数更改回调（IOT）
     * @param callback 
     */
    void RegisterStatusReportCallback(EU_PlatformType platform_type, std::function<void(nlohmann::json&)> callback);

    /**
     * @brief 主动推送service消息，订阅documents影子服务，获取最近的消息
     *
     * @note 比如：开机后要获取有没有静默升级
     * @note 注意：每次联网时都会检查，同时凌晨0:00~3:00也会每小时检查一次
     */
    void ReqIOTAllProps();

    void SendImportProps(EU_PlatformType platform_type);

private:
    void ParamMonitorThread();

    void RequestDevEnvThread();

    void FileTransferManagerThread();

    void IsStartUploadLog();

    void IsReportStatus();

    void IsUploadMapData();

    void IsUploadForbidData();

    void IsUploadMowReport();
    
    void IsUploadDataPoint();

    void IsUploadRtk();

    /**
     * @brief 检查静默升级定时任务（凌晨0:00~3:00每小时检查一次）
     */
    void CheckSilentOtaUpgrade();

    /**
     * @brief 属性推送
     * 
     * @param is_push_all 是否推送全量属性
     * @param push_platform 推送平台
     * @param change_status_json 
     */
    inline void PushStatus(bool is_push_all, EU_PlatformType push_platform, nlohmann::json& change_status_json);

    void ResetChangeStatus(nlohmann::json& status_json);

    void GetAllStatus(nlohmann::json& status_json);
private:
    bool is_monitor_thread_running_ {true};
    std::map<EU_PlatformType, std::function<void(nlohmann::json&)>> status_report_callbacks_;

    bool is_first_start_monitor_ {true};

    std::shared_ptr<ModelCloudStorage> upload_obj_     {nullptr};

    // 静默升级检查相关
    int last_check_hour_ {-1};  // 上次检查的小时数，避免同一小时重复检查
};