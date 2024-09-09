#include "status_manager_service.h"

#include "appointment_info.h"
#include "connect_status.h"
#include "dev_data_status.h"
#include "dev_model_status.h"
#include "dev_param_info.h"
#include "file_param_info.h"
#include "machine_info.h"

#include "cloud_file_service.h"
#include "model_manager.h"
#include "ld_log.h"
#include "event_service.h"
#include <chrono>

StatusManagerService::StatusManagerService()
{
    // TODO: Initialize the service manager
    AppointmentInfo::on_init();
    ConnectedStatus::on_init();
    DevDataStatus::on_init();
    DevModelStatus::on_init();
    DevParamInfo::on_init();
    MachineInfo::on_init();
    FileParamInfo::on_init();

    LOGI("===============ConnectedStatus::iot_state %d=======", ConnectedStatus::iot_state());

    //注册上报状态回调(原因，采用循环获取会存在临界状态情况，会有异常)
    ConnectedStatus::iot_state.RegisterChangedCallback([this](int status)
    {
        LOGI("iot_state is changed: bt_state: %d", status);
        if(status == 1){
            nlohmann::json change_status_json;
            PushStatus(true, EU_PlatformType::IOT_PLATFORM, change_status_json);
            PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
            ConnectedStatus::iot_state.reset();
        }
    });

    ConnectedStatus::app_active.RegisterChangedCallback([this](int status)
    {
        if(status == 1){
            nlohmann::json change_status_json;
            PushStatus(true, EU_PlatformType::IOT_PLATFORM, change_status_json);
            ConnectedStatus::app_active.reset();
        }
    });

    ConnectedStatus::bt_state.RegisterChangedCallback([this](int status){
        LOGI("bt_state is changed: bt_state: %d", status);
        if(status == 1){
            nlohmann::json change_status_json;
            PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
            ConnectedStatus::bt_state.reset();
        }
    });

    ConnectedStatus::bt_login_state.RegisterChangedCallback([this](int status){
        LOGI("bt_login_state is changed: bt_login_state: %d", status);
        if(status == 1){
            nlohmann::json change_status_json;
            PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
            ConnectedStatus::bt_state.reset();
        }
    });
}

void StatusManagerService::OnInit() 
{
    nlohmann::json change_status_json;
    PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
    PushStatus(true, EU_PlatformType::IOT_PLATFORM, change_status_json);
}

void StatusManagerService::StartMonitor()
{
    std::thread(&StatusManagerService::ParamMonitorThread, this).detach();
}

void StatusManagerService::ReqUpdateAllStatus()
{
    nlohmann::json change_status_json;
    PushStatus(true, EU_PlatformType::IOT_PLATFORM, change_status_json);
    PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
}

void StatusManagerService::ReqUpdateStatus(nlohmann::json root_json)
{
    nlohmann::json tmp_root_json = root_json;
    auto now_time = std::chrono::system_clock::now();
    uint64_t time_stamp = std::chrono::duration_cast<std::chrono::milliseconds>(now_time.time_since_epoch()).count();
    tmp_root_json.merge_patch({{"time_stamp", time_stamp}});
    tmp_root_json.merge_patch({{"generation", 2}});

    LOGD("pub status: %s", tmp_root_json.dump(4).c_str());

    auto itor = status_report_callbacks_.find(EU_PlatformType::IOT_PLATFORM);
    if(itor != status_report_callbacks_.end()){
        auto callback = itor->second;
        callback(tmp_root_json);
    }
}

void StatusManagerService::ParamMonitorThread()
{
    while (is_monitor_thread_running_)
    {
        IsStartUploadLog();

        IsUploadMapData();

        IsUploadForbidData();

        IsUploadMowReport();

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
    // LOGD("DevParamInfo::log_switch() %d, DevModelStatus::dev_model() %d, DevParamInfo::factory_reset() %d,  DevParamInfo::wifi_state() %d", 
    //     DevParamInfo::log_switch(), DevModelStatus::dev_model(), DevParamInfo::factory_reset(), ConnectedStatus::wifi_state());
    if(DevParamInfo::log_switch() == 1 && DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::CHARGE 
        && DevParamInfo::factory_reset() == 1 && ConnectedStatus::wifi_state() == 1){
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


void StatusManagerService::IsReportStatus()
{
    // 重置更改状态
    nlohmann::json change_status_json;

    if(ConnectedStatus::iot_state() == 1 || ConnectedStatus::bt_state() == 1){
        ResetChangeStatus(change_status_json);
    }

    if(change_status_json.empty() || change_status_json.is_null()){
        return;
    }

    if(ConnectedStatus::iot_state() == 1){
        PushStatus(false, EU_PlatformType::IOT_PLATFORM, change_status_json);
    }

    if(ConnectedStatus::bt_state() == 1){
        PushStatus(false, EU_PlatformType::BLE_PLATFORM, change_status_json);
    }
}

void StatusManagerService::IsUploadMapData()
{
    auto map_cloud_handle_obj = CloudFileService::Instance()->GetMapCloudHandle();
    if(map_cloud_handle_obj == nullptr)
        return;

    // wifi已连接
    if(ConnectedStatus::wifi_state() == 1 && DevParamInfo::factory_reset() == 1 &&
        DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::MAPPING){

        // 地图数据无需上传，并终止上传线程
        if(FileParamInfo::cur_used_map_id().empty()){
            map_cloud_handle_obj->StopUploadMapThread();
            return;
        }
        // 判断地图数据是否已上传，未上传则开启上传线程
        if(FileParamInfo::cur_used_map_id() != FileParamInfo::has_uploaded_map_id() ||
            FileParamInfo::cur_used_map_id() != FileParamInfo::has_uploaded_map_id()){
            map_cloud_handle_obj->StartUploadMapThread();
        }
    }else{
        // wifi断开关闭上传线程
         map_cloud_handle_obj->StopUploadMapThread();
    }
}

void StatusManagerService::IsUploadForbidData()
{
    auto map_cloud_handle_obj = CloudFileService::Instance()->GetMapCloudHandle();
    if(map_cloud_handle_obj == nullptr)
        return;

    // wifi已连接，并且是非出厂状态，并且非建图中
    if(ConnectedStatus::wifi_state() == 1 && DevParamInfo::factory_reset() == 1 &&
        DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::MAPPING){

        if(FileParamInfo::cur_used_forbid_id().empty()){
            map_cloud_handle_obj->StopUploadForbidThread();
            return;
        }
        // TODO: 上传地图数据
        if(FileParamInfo::cur_used_forbid_id() != FileParamInfo::has_uploaded_forbid_id()){
            map_cloud_handle_obj->StartUploadForbidThread();
        }
    }else{
        map_cloud_handle_obj->StopUploadForbidThread();
    }
}

void StatusManagerService::IsUploadMowReport()
{
    auto record_cloud_handle_obj = CloudFileService::Instance()->GetRecordCloudHandle();
    if(record_cloud_handle_obj == nullptr)
        return;

    if(ConnectedStatus::wifi_state() == 1 && DevParamInfo::factory_reset() == 1){

        std::set<std::string> file_vec;
        record_cloud_handle_obj->GetNotUploadFile(file_vec);
        if(file_vec.size() > 0){
            record_cloud_handle_obj->StartUploadThread();
        }
    }else{
        record_cloud_handle_obj->StopUploadThread();
    }
}

void StatusManagerService::PushStatus(bool is_push_all, EU_PlatformType push_platform, nlohmann::json& change_status_json)
{
    auto now_time = std::chrono::system_clock::now();
    uint64_t time_stamp = std::chrono::duration_cast<std::chrono::milliseconds>(now_time.time_since_epoch()).count();
    change_status_json.merge_patch({{"time_stamp", time_stamp}});
    change_status_json.merge_patch({{"generation", 2}});

    auto itor = status_report_callbacks_.find(push_platform);
    if(itor != status_report_callbacks_.end()){
        auto callback = itor->second;
        if(is_push_all){
            nlohmann::json all_status_json;
            GetAllStatus(all_status_json);
            all_status_json.merge_patch({{"time_stamp", time_stamp}});
            all_status_json.merge_patch({{"generation", 2}});
            callback(all_status_json);
            // LOGD("pub status: %s", all_status_json.dump(4).c_str());

            if(all_status_json.contains("anti_loss_pose")){
                EventBusService::Instance()->SendEvent(EV_APP_ANTI_LOSS_POSE_UPDATE); // 更新预约
            }
        }else{
            callback(change_status_json);
            // LOGD("pub status: %s", change_status_json.dump(4).c_str());

            if(change_status_json.contains("anti_loss_pose")){
                EventBusService::Instance()->SendEvent(EV_APP_ANTI_LOSS_POSE_UPDATE); // 更新预约
            }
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
    FileParamInfo::get_changed_status(status_json);
}

void StatusManagerService::GetAllStatus(nlohmann::json& status_json)
{
    AppointmentInfo::get_all_status(status_json);
    ConnectedStatus::get_all_status(status_json);
    DevDataStatus::get_all_status(status_json);
    DevModelStatus::get_all_status(status_json);
    DevParamInfo::get_all_status(status_json);
    FileParamInfo::get_all_status(status_json);
}