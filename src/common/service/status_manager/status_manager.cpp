#include "status_manager.h"

#include "appointment_info.h"
#include "connect_status.h"
#include "dev_data_status.h"
#include "dev_model_status.h"
#include "dev_param_info.h"

#include "file_manager.h"
#include "service_manager.h"

void StatusManager::OnInit() 
{
    // TODO: Initialize the service manager
    AppointmentInfo::on_init();
    ConnectedStatus::on_init();
    DevDataStatus::on_init();
    DevModelStatus::on_init();
    DevParamInfo::on_init();
}

void StatusManager::StartMonitor()
{
    std::thread(&StatusManager::ParamMonitorThread, this).detach();
}

void StatusManager::ParamMonitorThread()
{
    while (is_monitor_thread_running_)
    {
        if(DevParamInfo::log_switch() == 1 && DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::BACK_TO_DOCK){
            // TODO: 开启日志上传
            StartUploadLog(true);
        }else{
            // TODO: 关闭日志上传
            StartUploadLog(false);
        }

        if( (ConnectedStatus::iot_state() == 1) && (ConnectedStatus::app_active() == 1)){
            // TODO: 推送IOT状态
            bool is_report_all = false; // 推送所有状态
            if(ConnectedStatus::iot_state){
                is_report_all = true;
                ConnectedStatus::iot_state.reset();
            }
            if(ConnectedStatus::app_active){
                is_report_all = true;
                ConnectedStatus::app_active.reset();
            }

            auto itor = status_report_callbacks_.find(EU_PlatformType::IOT_PLATFORM);
            if(itor != status_report_callbacks_.end()){
                auto callback = itor->second;
                ReportStatus(is_report_all, callback);
            }
        }

        if(ConnectedStatus::bt_state() == 1 && ConnectedStatus::bt_state){
            // TODO: 推送蓝牙状态
            bool is_report_all = false;  // 推送所有状态
            if(ConnectedStatus::bt_state){
                is_report_all = true;
                ConnectedStatus::bt_state.reset();
            }

            auto itor = status_report_callbacks_.find(EU_PlatformType::BLE_PLATFORM);
            if(itor != status_report_callbacks_.end()){
                auto callback = itor->second;
                ReportStatus(is_report_all, callback);
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

void StatusManager::RegisterStatusReportCallback(EU_PlatformType platform_type, std::function<void(nlohmann::json&)> callback)
{
    status_report_callbacks_.emplace(platform_type, callback);
}

void StatusManager::ReportStatus(bool is_report_all, std::function<void(nlohmann::json&)> callback)
{
    nlohmann::json root_json;
    if(is_report_all){
        AppointmentInfo::get_all_status(root_json);
        ConnectedStatus::get_all_status(root_json);
        DevDataStatus::get_all_status(root_json);
        DevModelStatus::get_all_status(root_json);
        DevParamInfo::get_all_status(root_json);
    }else{
        AppointmentInfo::get_changed_status(root_json);
        ConnectedStatus::get_changed_status(root_json);
        DevDataStatus::get_changed_status(root_json);
        DevModelStatus::get_changed_status(root_json);
        DevParamInfo::get_changed_status(root_json);

        if(root_json.empty()){
            return;
        }
    }

    callback(root_json);
}

void StatusManager::StartUploadLog(bool is_upload)
{   
    auto file_mgr_obj = service_manager_ptr_->GetService<FileManager>();
    if(file_mgr_obj == nullptr)
        return;

    auto upload_log_obj = file_mgr_obj->GetLogUpload();
    if(is_upload){
        if(upload_log_obj->IsThreadFinish()){
            upload_log_obj->StartUploadThread();
        }
    }
    else{
        if(!upload_log_obj->IsThreadFinish()){
            upload_log_obj->StopUploadThread();
        }
    }
}