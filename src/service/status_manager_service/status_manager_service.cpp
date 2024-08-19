#include "status_manager_service.h"

#include "appointment_info.h"
#include "connect_status.h"
#include "dev_data_status.h"
#include "dev_model_status.h"
#include "dev_param_info.h"

#include "cloud_file_service.h"
#include "model_manager.h"

void StatusManagerService::OnInit() 
{
    // TODO: Initialize the service manager
    AppointmentInfo::on_init();
    ConnectedStatus::on_init();
    DevDataStatus::on_init();
    DevModelStatus::on_init();
    DevParamInfo::on_init();
}

void StatusManagerService::StartMonitor()
{
    std::thread(&StatusManagerService::ParamMonitorThread, this).detach();
}

void StatusManagerService::ParamMonitorThread()
{
    while (is_monitor_thread_running_)
    {
        IsStartUploadLog();
        IsConnectIotNet();

        
        // TODO: 该流程放置在结尾，因为上报状态会重置状态更改标志位
        IsReportStatus();
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

void StatusManagerService::RegisterStatusReportCallback(EU_PlatformType platform_type, std::function<void(nlohmann::json&)> callback)
{
    status_report_callbacks_.emplace(platform_type, callback);
}

void StatusManagerService::IsStartUploadLog()
{   
    bool is_upload = false; // TODO: 获取日志上传状态
    if(DevParamInfo::log_switch() == 1 && DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::BACK_TO_DOCK){
        // TODO: 开启日志上传
        is_upload = true;
    }

    auto log_cloud_handle_obj = CloudFileService::Instance()->GetLogCloudHandle();
    if(log_cloud_handle_obj == nullptr)
        return;

    if(is_upload){
        if(log_cloud_handle_obj->IsThreadFinish()){
            log_cloud_handle_obj->StartUploadThread();
        }
    }
    else{
        if(!log_cloud_handle_obj->IsThreadFinish()){
            log_cloud_handle_obj->StopUploadThread();
        }
    }
}

void StatusManagerService::IsConnectIotNet()
{
    // STA连接成功
    if(ConnectedStatus::wifi_state && ConnectedStatus::wifi_state() == 1){
        // TODO: 连接IOT网络
        auto iot_model = ModelManager::Instance()->IotNetWorkModel();
        if(iot_model){
            iot_model->Start();
        }
    }

    // 4G
    if(ConnectedStatus::net4g_state && ConnectedStatus::net4g_state() == 1){
        // TODO: 连接IOT网络
        auto iot_model = ModelManager::Instance()->IotNetWorkModel();
        if(iot_model){
            iot_model->Start();
        }
    }
}

void StatusManagerService::IsReportStatus()
{
    // 重置更改状态
    nlohmann::json change_status_json;
    ResetChangeStatus(change_status_json);

    // 向IOT推送状态
    if( (ConnectedStatus::iot_state() == 1) && (ConnectedStatus::app_active() == 1)){
        // TODO: 推送IOT状态
        bool is_push_all = false; // 推送所有状态
        if(ConnectedStatus::iot_state){
            is_push_all = true;
            ConnectedStatus::iot_state.reset();
        }
        if(ConnectedStatus::app_active){
            is_push_all = true;
            ConnectedStatus::app_active.reset();
        }

        PushStatus(is_push_all, EU_PlatformType::IOT_PLATFORM, change_status_json);
    }

    // 向蓝牙推送状态
    if(ConnectedStatus::bt_state() == 1 && ConnectedStatus::bt_state){
        // TODO: 推送蓝牙状态
        bool is_push_all = false;  // 推送所有状态
        if(ConnectedStatus::bt_state){
            is_push_all = true;
            ConnectedStatus::bt_state.reset();
        }

        PushStatus(is_push_all, EU_PlatformType::BLE_PLATFORM, change_status_json);
    }
}

void StatusManagerService::PushStatus(bool is_push_all, EU_PlatformType push_platform, nlohmann::json& change_status_json)
{
    auto itor = status_report_callbacks_.find(push_platform);
    if(itor != status_report_callbacks_.end()){
        auto callback = itor->second;
        if(is_push_all){
            nlohmann::json all_status_json;
            GetAllStatus(all_status_json);
            callback(all_status_json);
        }else{
            callback(change_status_json);
        }
    }
}

void StatusManagerService::ResetChangeStatus(nlohmann::json& status_json)
{
    AppointmentInfo::get_changed_status(status_json);
    ConnectedStatus::get_changed_status(status_json);
    DevDataStatus::get_changed_status(status_json);
    DevModelStatus::get_changed_status(status_json);
    DevParamInfo::get_changed_status(status_json);
}

void StatusManagerService::GetAllStatus(nlohmann::json& status_json)
{
    AppointmentInfo::get_all_status(status_json);
    ConnectedStatus::get_all_status(status_json);
    DevDataStatus::get_all_status(status_json);
    DevModelStatus::get_all_status(status_json);
    DevParamInfo::get_all_status(status_json);
}