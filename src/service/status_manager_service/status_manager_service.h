#pragma once

#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <nlohmann/json.hpp>

enum class EU_PlatformType : std::uint8_t
{
    IOT_PLATFORM,    // IOT平台
    BLE_PLATFORM,    // 蓝牙平台
};

class StatusManagerService
{
private:
    StatusManagerService(){}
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
    
    /**
     * @brief 注册参数更改回调（IOT）
     * @param callback 
     */
    void RegisterStatusReportCallback(EU_PlatformType platform_type, std::function<void(nlohmann::json&)> callback);

private:
    void ParamMonitorThread();

    void ReportStatus(bool is_report_all, std::function<void(nlohmann::json&)> callback);

    void IsStartUploadLog();

    void IsConnectIotNet();
private:
    bool is_monitor_thread_running_ {true};
    std::map<EU_PlatformType, std::function<void(nlohmann::json&)>> status_report_callbacks_;
};