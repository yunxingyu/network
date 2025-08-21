#include "status_manager_service.h"

#include "appointment_info.h"
#include "connect_status.h"
#include "dev_data_status.h"
#include "dev_model_status.h"
#include "dev_param_info.h"
#include "file_param_info.h"
#include "machine_info.h"
#include "connect_status.h"

#include "cloud_file_service.h"
#include "event_service.h"
#include "ld_log.h"
#include "model_manager.h"
#include "platform_type.h"
#include <chrono>

StatusManagerService::StatusManagerService() {
    AppointmentInfo::on_init();
    ConnectedStatus::on_init();
    DevDataStatus::on_init();
    DevModelStatus::on_init();
    DevParamInfo::on_init();
    MachineInfo::on_init();
    FileParamInfo::on_init();
}

void StatusManagerService::OnInit() {
    // 注册上报状态回调(原因，采用循环获取会存在临界状态情况，会有异常)
    ConnectedStatus::iot_state.RegisterChangedCallback([this](int status) {
        LOGI("iot_state is changed: iot_state: %d", status);
        if (status == 1) {
            nlohmann::json change_status_json;
            PushStatus(true, EU_PlatformType::IOT_PLATFORM, change_status_json);
            PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
        }
    });

    ConnectedStatus::app_active.RegisterChangedCallback([this](int status) {
        if (status == 1) {
            nlohmann::json change_status_json;
            PushStatus(true, EU_PlatformType::IOT_PLATFORM, change_status_json);
        }
    });

    ConnectedStatus::bt_state.RegisterChangedCallback([this](int status) {
        LOGI("bt_state is changed: bt_state: %d", status);
        if (status == 1) {
            SendImportProps(EU_PlatformType::BLE_PLATFORM);
            //nlohmann::json change_status_json;
            //PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
        }
    });

    nlohmann::json change_status_json;
    PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
    PushStatus(true, EU_PlatformType::IOT_PLATFORM, change_status_json);
}

void StatusManagerService::StartMonitor() {
    upload_obj_ = ModelManager::Instance()->CreateCloudStorageModel();
    LOGW("upload_obj_:%p", upload_obj_.get());

    if (MachineInfo::url_prefix == "") {
        LOGI("need get url_prefix");
        std::thread(&StatusManagerService::RequestDevEnvThread, this).detach();
    }

    std::thread(&StatusManagerService::ParamMonitorThread, this).detach();
}

void StatusManagerService::ReqUpdateAllStatus() {
    nlohmann::json change_status_json;
    PushStatus(true, EU_PlatformType::IOT_PLATFORM, change_status_json);
    PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
}

void StatusManagerService::ReqUpdateStatus(nlohmann::json root_json) {
    nlohmann::json tmp_root_json = root_json;
    tmp_root_json.merge_patch({{"generation", 2}});

    LOGD("pub status: %s", tmp_root_json.dump(4).c_str());

    auto itor = status_report_callbacks_.find(EU_PlatformType::IOT_PLATFORM);
    if (itor != status_report_callbacks_.end()) {
        auto callback = itor->second;
        callback(tmp_root_json);
    }
}

void StatusManagerService::ParamMonitorThread() {
    LOGD("log_switch():%d, dev_model():%d, wifi_state():%d", DevParamInfo::log_switch(), DevModelStatus::dev_model(), ConnectedStatus::wifi_state());
    while (is_monitor_thread_running_) {
        if (MachineInfo::url_prefix == "") {
            SleepMs(1000);
            continue;
        }

        IsUploadMapData();

        IsUploadForbidData();

        IsUploadRidData();

        IsUploadMowReport();

        IsStartUploadLog();

        // TODO: 该流程放置在结尾，因为上报状态会重置状态更改标志位
        IsReportStatus();
        std::this_thread::sleep_for(std::chrono::milliseconds(200)); // 太慢会影响按钮反馈
    }
}

void StatusManagerService::RequestDevEnvThread() {
    ModelCloudStorage *rawPtr = upload_obj_.get();
    AwsS3::AwsS3Platform *derivedPtr = dynamic_cast<AwsS3::AwsS3Platform *>(rawPtr);
    
    while (is_monitor_thread_running_) {
        if (MachineInfo::dev_sn == "") {
            LOGE("SN is null WARNING");
            SleepMs(1000);
            continue;
        }

        if (derivedPtr) {
            if (derivedPtr->RequestDevEnv()) {
                break;
            }
        }
    }
}

void StatusManagerService::RegisterStatusReportCallback(EU_PlatformType platform_type, std::function<void(nlohmann::json &)> callback) {
    status_report_callbacks_.emplace(platform_type, callback);
}

void StatusManagerService::IsStartUploadLog() {
    bool is_upload = false; // TODO: 获取日志上传状态
    if (DevParamInfo::log_switch() == 1 && DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::CHARGE && ConnectedStatus::wifi_state() == 1) {
        // TODO: 开启日志上传
        is_upload = true;
    }

    auto log_cloud_handle_obj = CloudFileService::Instance()->GetLogCloudHandle();
    if (log_cloud_handle_obj == nullptr)
        return;

    if (is_upload == true && log_cloud_handle_obj->IsThreadRunning() == false) {
        log_cloud_handle_obj->StartUploadThread();
    } else if (is_upload == false && log_cloud_handle_obj->IsThreadRunning() == true) {
        log_cloud_handle_obj->StopUploadThread();
    }
}

void StatusManagerService::IsReportStatus() {
    // 重置更改状态
    nlohmann::json change_status_json;

    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        if (ConnectedStatus::iot_state() == 1 || ConnectedStatus::bt_state() == 1) {
            ResetChangeStatus(change_status_json);
        }
    } else if (PlatformUtils::GetCurrentPlatformType() == PlatformType::IROBOT_IOT) {
        ResetChangeStatus(change_status_json);
    }

    if (change_status_json.empty() || change_status_json.is_null()) {
        return;
    }

    // 根据平台类型决定上报逻辑
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        if (ConnectedStatus::iot_state() == 1) {
            LOGD("IsReportStatus iot: %s", change_status_json.dump(4).c_str());
            PushStatus(false, EU_PlatformType::IOT_PLATFORM, change_status_json);
        }
    } else if (PlatformUtils::GetCurrentPlatformType() == PlatformType::IROBOT_IOT) {
        LOGD("IsReportStatus iot (iRobot): %s", change_status_json.dump(4).c_str());
        PushStatus(false, EU_PlatformType::IOT_PLATFORM, change_status_json);
    }

    if (ConnectedStatus::bt_state() == 1) {
        //LOGD("IsReportStatus BT: %s", change_status_json.dump(4).c_str());
        PushStatus(false, EU_PlatformType::BLE_PLATFORM, change_status_json);
    }
}

void StatusManagerService::IsUploadMapData() {
    auto map_cloud_handle_obj = CloudFileService::Instance()->GetMapCloudHandle();
    if (map_cloud_handle_obj == nullptr)
        return;

    // wifi已连接/4G
    if ((ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1) && DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::MAPPING) {
        // 地图数据无需上传，并终止上传线程
        if (FileParamInfo::cur_used_map_id().empty()) {
            map_cloud_handle_obj->StopUploadMapThread();
            return;
        }
        // 判断地图数据是否已上传，未上传则开启上传线程
        if (FileParamInfo::cur_used_map_id() != FileParamInfo::has_uploaded_map_id()) {
            map_cloud_handle_obj->StartUploadMapThread();
        }
    } else {
        if (FileParamInfo::is_mapping) {
            map_cloud_handle_obj->StopUploadMapThread();
        }
    }
}

void StatusManagerService::IsUploadForbidData() {
    auto map_cloud_handle_obj = CloudFileService::Instance()->GetMapCloudHandle();
    if (map_cloud_handle_obj == nullptr)
        return;

    if ((ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1) 
        /*&& DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::MAPPING */) {

        if(FileParamInfo::need_upload_area)
        {
            // FileParamInfo::need_upload_area = false; . 换到文件传成功再改成false
            map_cloud_handle_obj->StartUploadMapAreaThread();
        }
    } else {
        //LOGW(" StopUploadMapAreaThread ...... ");
        //map_cloud_handle_obj->StopUploadMapAreaThread();
    }
}

void StatusManagerService::IsUploadRidData() {
    auto map_cloud_handle_obj = CloudFileService::Instance()->GetMapCloudHandle();
    if (map_cloud_handle_obj == nullptr) {
        return;
    }

    if (ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1) {
        if (FileParamInfo::need_upload_rid_area) {
            map_cloud_handle_obj->StartUploadMapRidAreaThread();
        }
    }
}

void StatusManagerService::IsUploadMowReport() {
    auto record_cloud_handle_obj = CloudFileService::Instance()->GetRecordCloudHandle();
    if (record_cloud_handle_obj == nullptr)
        return;

    if (ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1) {
        std::set<std::string> file_vec;
        if (record_cloud_handle_obj->IsNeedUpload()) {
            record_cloud_handle_obj->StartUploadThread();
        }
    } else {
        record_cloud_handle_obj->StopUploadThread();
    }
}

void StatusManagerService::PushStatus(bool is_push_all, EU_PlatformType push_platform, nlohmann::json &change_status_json) {
    
    if (push_platform == EU_PlatformType::BLE_PLATFORM) {
        if (0 == ConnectedStatus::bt_state()) {
            LOGD("blt not connect, can not send data ... ");
            return;
        }
    }

    auto itor = status_report_callbacks_.find(push_platform);
    if (itor != status_report_callbacks_.end()) {
        auto callback = itor->second;
        if (is_push_all) {
            nlohmann::json all_status_json;
            GetAllStatus(all_status_json);
            callback(all_status_json);
            // LOGD("pub status: %s", all_status_json.dump(4).c_str());
            // TODO. 蓝牙模块发全量，可能会因为数据量太大而发送失败。
            if (all_status_json.contains("anti_loss_pose")) {
                EventBusService::Instance()->SendEvent(EV_APP_ANTI_LOSS_POSE_UPDATE); // 更新预约
            }
        } else {
            // LOGD("PushStatus status: %s", change_status_json.dump(4).c_str());
            callback(change_status_json);            

            if (change_status_json.contains("anti_loss_pose")) {
                EventBusService::Instance()->SendEvent(EV_APP_ANTI_LOSS_POSE_UPDATE); // 更新预约
            }
        }
    }
}

void StatusManagerService::ResetChangeStatus(nlohmann::json &status_json) {
    AppointmentInfo::get_changed_status(status_json);
    ConnectedStatus::get_changed_status(status_json);
    DevDataStatus::get_changed_status(status_json);
    DevModelStatus::get_changed_status(status_json);
    DevParamInfo::get_changed_status(status_json);
    FileParamInfo::get_changed_status(status_json);
}

void StatusManagerService::GetAllStatus(nlohmann::json &status_json) {
    AppointmentInfo::get_all_status(status_json);
    ConnectedStatus::get_all_status(status_json);
    DevDataStatus::get_all_status(status_json);
    DevModelStatus::get_all_status(status_json);
    DevParamInfo::get_all_status(status_json);
    FileParamInfo::get_all_status(status_json);
}

    // 主动推送service消息，订阅documents影子服务，获取最近的消息
    // 比如：开机后要获取有没有静默升级
void StatusManagerService::ReqIOTAllProps() {
    // std::string req_data = "{\"state\":{\"desired\":{\"req_data\":\"test111\"}}}";
    nlohmann::json root;
    root["state"]["desired"]["req_data"] = "test111";
    //LOGD("pub status: %s", root.dump(4).c_str());
    ReqUpdateStatus(root);
}

// 发送一些重要的字段。蓝牙连接状态变化的时候。
void StatusManagerService::SendImportProps(EU_PlatformType platform_type)
{
    if (platform_type == EU_PlatformType::BLE_PLATFORM) {
        if (0 == ConnectedStatus::bt_state()) {
            LOGD("blt not connect, can not send data ... ");
            return;
        }
    }

    nlohmann::json all_status_json;
    GetAllStatus(all_status_json);
    std::vector<std::string> vecImport;
    vecImport.push_back("robot_sta");
    vecImport.push_back("map_sta");
    vecImport.push_back("acc_sta");
    vecImport.push_back("has_map");
    vecImport.push_back("wifi_state");
    vecImport.push_back("4g_state");
    vecImport.push_back("rtk_state");
    vecImport.push_back("bt_state");
    nlohmann::json send_data;  // 取一些比较重要的发送。
    for (auto iii : vecImport) {
        if (all_status_json.contains(iii.c_str())) {
            send_data[iii.c_str()] = all_status_json[iii.c_str()];
        }
    }
    LOGD(" SendImportProps SendData:%s", send_data.dump(4).c_str());
    PushStatus(false, platform_type, send_data);
}