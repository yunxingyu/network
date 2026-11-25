#include "status_manager_service.h"
#include "connect_status.h"
#include "dev_model_status.h"
#include "dev_param_info.h"
#include "file_param_info.h"
#include "machine_info.h"
#include "connect_status.h"
#include "map_status.h"

#include "cloud_file_service.h"
#include "event_service.h"
#include "ld_log.h"
#include "model_manager.h"
#include "platform_type.h"
#include "date_time.h"
#include "ctrl_handle.h"
#include "business_service.h"
#include <chrono>
#include "aws_iot_platform.h"
#include "default_config.h"
#include "network_config.h"

StatusManagerService::StatusManagerService() {
    ConnectedStatus::on_init();
    DevModelStatus::on_init();
    DevParamInfo::on_init();
    MachineInfo::on_init();
    FileParamInfo::on_init();
    MapStatus::on_init();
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

    ConnectedStatus::app_online.RegisterChangedCallback([this](int status) {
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
}

void StatusManagerService::StartMonitor() {
    upload_obj_ = ModelManager::Instance()->CreateCloudStorageModel();
    LOGW("upload_obj_:%p", upload_obj_.get());

    if (MachineInfo::url_prefix == "") {
        LOGI("need get url_prefix");
        std::thread(&StatusManagerService::RequestDevEnvThread, this).detach();
    }

    std::thread(&StatusManagerService::ParamMonitorThread, this).detach();

    std::thread(&StatusManagerService::FileTransferManagerThread, this).detach();
}

void StatusManagerService::ReqUpdateAllStatus() {
    nlohmann::json change_status_json;
    PushStatus(true, EU_PlatformType::IOT_PLATFORM, change_status_json);
    PushStatus(true, EU_PlatformType::BLE_PLATFORM, change_status_json);
}

void StatusManagerService::ReqUpdateStatus(nlohmann::json root_json) {
    nlohmann::json tmp_root_json = root_json;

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

        // 检查静默升级（凌晨0:00~3:00每小时检查一次）
        CheckSilentOtaUpgrade();

        // TODO: 该流程放置在结尾，因为上报状态会重置状态更改标志位
        IsReportStatus();
        std::this_thread::sleep_for(std::chrono::milliseconds(200)); // 太慢会影响按钮反馈
    }
}

void StatusManagerService::FileTransferManagerThread() {
    LOGD("FileTransferManagerThread start");
    while (is_monitor_thread_running_) {
        if (MachineInfo::url_prefix == "") {
            SleepMs(1000);
            continue;
        }

        IsUploadMapData();

        IsUploadForbidData();

        IsUploadMowReport();

        IsUploadDataPoint();

        IsUploadRtk();

        IsStartUploadLog();

        std::this_thread::sleep_for(std::chrono::milliseconds(200));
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
    bool is_upload = false;
    auto dev_model = DevModelStatus::dev_model();
    int log_switch = DevParamInfo::log_switch();
    int wifi_state = ConnectedStatus::wifi_state();

    if (log_switch == 1 &&
        (dev_model == DevModelStatus::EU_DevModel::CHARGE ||
         dev_model == DevModelStatus::EU_DevModel::IDLE ||
         dev_model == DevModelStatus::EU_DevModel::PAUSE) &&
        wifi_state == 1) {
        // 主动上传只允许走WiFi出口。wifi_state是图标级状态, 弱网(WM_STA_POOR)下保持1, 不反映真实出口路由;
        // 若4G默认路由已建立(出口为usb0), 继续上传会把日志流量静默打到4G(漫游资费)。
        // 因此叠加路由级判断: 网络模式为STA 且 4G默认路由不存在。
        // IsExist4GNet()内部走popen, 这里限频1秒探测一次并缓存, 避免本线程200ms一轮的高频shell开销。
        static uint64_t last_net_check_ms = 0;
        static bool net_ok_cached = false;
        uint64_t now_ms = GetSystemTickMs();
        if (now_ms - last_net_check_ms >= 1000) {
            last_net_check_ms = now_ms;
            net_ok_cached = (NETWORK_CONFIG->GetNetMode() == CNM_STA &&
                             NETWORK_CONFIG->IsExist4GNet() == false);
        }
        if (net_ok_cached) {
            is_upload = true;
        }
    }

    auto log_cloud_handle_obj = CloudFileService::Instance()->GetLogCloudHandle();
    if (log_cloud_handle_obj == nullptr)
        return;

    if (is_upload == true && log_cloud_handle_obj->IsThreadRunning() == false) {
        LOGI("DRC_UPLOAD_START: conditions met, starting upload thread");
        log_cloud_handle_obj->StartUploadThread();
    } else if (is_upload == false && log_cloud_handle_obj->IsThreadRunning() == true) {
        LOGI("DRC_UPLOAD_STOP: conditions lost, stopping upload thread");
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
        if (ConnectedStatus::iot_state() == 1) {
            LOGD("IsReportStatus iot (iRobot): %s", change_status_json.dump(4).c_str());
            PushStatus(false, EU_PlatformType::IOT_PLATFORM, change_status_json);
        }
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
    if ((ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1)) {
        // 判断地图数据是否已上传，未上传则开启上传线程
        if ((!FileParamInfo::cur_used_map_id().empty() && FileParamInfo::cur_used_map_id() != FileParamInfo::has_uploaded_map_id()) || 
            (!FileParamInfo::cur_used_plan_id().empty() && FileParamInfo::cur_used_plan_id() != FileParamInfo::has_uploaded_plan_id()) ||
            MapStatus::cur_used_multi_map_md5() != MapStatus::has_uploaded_multi_map_md5()) {
            map_cloud_handle_obj->StartUploadMapThread();
        }
    }
}

void StatusManagerService::IsUploadForbidData() {
    auto map_cloud_handle_obj = CloudFileService::Instance()->GetMapCloudHandle();
    if (map_cloud_handle_obj == nullptr)
        return;

    if ((ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1)) {
        if (FileParamInfo::cur_used_area_id().empty()) {
            map_cloud_handle_obj->StopUploadMapAreaThread();
            return;
        }
        if (FileParamInfo::cur_used_area_id() != FileParamInfo::has_uploaded_area_id()) {
            map_cloud_handle_obj->StartUploadMapAreaThread();
        }
    }
}

void StatusManagerService::IsUploadMowReport() {
    auto record_cloud_handle_obj = CloudFileService::Instance()->GetRecordCloudHandle();
    if (record_cloud_handle_obj == nullptr)
        return;

    if (ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1) {
        if (record_cloud_handle_obj->IsThreadFinish() == true && record_cloud_handle_obj->IsNeedUpload()) {
            record_cloud_handle_obj->StartUploadThread();
        }
    } else {
        record_cloud_handle_obj->StopUploadThread();
    }
}

void StatusManagerService::IsUploadDataPoint() {
    // 检查是否需要上传数据点
    if (!FileParamInfo::need_upload_data_point()) {
        return;
    }

    // 检查网络状态
    if (ConnectedStatus::wifi_state() != 1 && ConnectedStatus::net4g_state() != 1) {
        LOGD("IsUploadDataPoint: network not connected, skip upload");
        return;
    }

    auto data_point_cloud_handle_obj = CloudFileService::Instance()->GetDataPointCloudHandle();
    if (data_point_cloud_handle_obj == nullptr) {
        return;
    }

    if (ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1) {
        if (data_point_cloud_handle_obj->IsThreadRunning() == false) {
            data_point_cloud_handle_obj->StartUploadThread();
        }
    } else {
        data_point_cloud_handle_obj->StopUploadThread();
    }
}

void StatusManagerService::IsUploadRtk() {
    // 检查RTK文件是否需要上传
    if (FileParamInfo::rtk_state() != UPLOAD_IN_PROGRESS) {
        return;
    }

    if (ConnectedStatus::wifi_state() != 1 && ConnectedStatus::net4g_state() != 1) {
        LOGD("IsUploadRtk: network not connected, skip upload");
        return;
    }

    auto rtk_cloud_handle_obj = CloudFileService::Instance()->GetRtkCloudHandle();
    if (rtk_cloud_handle_obj == nullptr) {
        return;
    }

    if (ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1) {
        if (rtk_cloud_handle_obj->IsThreadRunning() == false) {
            rtk_cloud_handle_obj->StartRtkUploadThread();
        }
    } else {
        rtk_cloud_handle_obj->StopRtkUploadThread();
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
    ConnectedStatus::get_changed_status(status_json);
    DevModelStatus::get_changed_status(status_json);
    DevParamInfo::get_changed_status(status_json);
    FileParamInfo::get_changed_status(status_json);
    MapStatus::get_changed_status(status_json);
}

void StatusManagerService::GetAllStatus(nlohmann::json &status_json) {
    ConnectedStatus::get_all_status(status_json);
    DevModelStatus::get_all_status(status_json);
    DevParamInfo::get_all_status(status_json);
    FileParamInfo::get_all_status(status_json);
    MapStatus::get_all_status(status_json);
}

void StatusManagerService::ReqIOTAllProps() {
    // 在发送请求之前，将is_connect_first_msg_置为true，以便能够接收documents消息
    auto iot_model_obj = ModelManager::Instance()->IotNetWorkModel();
    if (iot_model_obj) {
        auto aws_iot_platform = std::dynamic_pointer_cast<Aws::Iot::AwsIotPlatFrom>(iot_model_obj);
        if (aws_iot_platform) {
            aws_iot_platform->SetConnectFirstMsg(true);
            LOGD("ReqIOTAllProps: SetConnectFirstMsg(true) called");
        }
    }

    nlohmann::json root;
    root["state"]["desired"]["req_data"] = "test111";
    // LOGD("pub status: %s", root.dump(4).c_str());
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
    vecImport.push_back("mode");
    vecImport.push_back("map_sta");
    vecImport.push_back("acc_sta");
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

void StatusManagerService::CheckSilentOtaUpgrade() {
    // 只在联网状态下检查
    if (ConnectedStatus::iot_state() != 1) {
        return;
    }

    // 获取当前时间
    tm* local_time = GetSystemLocalTime();
    if (local_time == nullptr) {
        return;
    }

    int current_hour = local_time->tm_hour;

    // 只在凌晨0:00~3:00之间检查
    if (current_hour < 0 || current_hour > 3) {
        last_check_hour_ = -1;  // 重置，以便下次进入时间段时能检查
        return;
    }

    // 每小时只检查一次
    if (last_check_hour_ == current_hour) {
        return;
    }

    // 检查是否已经在下载静默升级，如果是则不需要再次触发
    auto ctrl_handle = BusinessService::Instance()->GetCtrlHandle();
    if (ctrl_handle != nullptr && ctrl_handle->IsDownloadingSilentOta()) {
        LOGD("CheckSilentOtaUpgrade: silent OTA is already downloading, skip check");
        last_check_hour_ = current_hour;  // 记录当前小时，避免重复检查
        return;
    }

    last_check_hour_ = current_hour;
    LOGD("CheckSilentOtaUpgrade: current hour=%d, checking for silent OTA upgrade", current_hour);
    ReqIOTAllProps();

    // TODO: 测试代码，每分钟检查一次
    // static uint64_t last_check_time_ms = 0;
    // uint64_t current_time_ms = GetSystemTickMs();
    // if (current_time_ms - last_check_time_ms > 1000 * 60) {
    //     last_check_time_ms = current_time_ms;

    //     ReqIOTAllProps();
    // }
}