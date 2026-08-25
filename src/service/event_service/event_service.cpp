#include "event_service.h"
#include "business_service.h"
#include "cloud_file_service.h"
#include "connect_status.h"
#include "data_protocol.h"
#include "date_time.h"
#include "dev_model_status.h"
#include "dev_param_info.h"
#include "dev_shm.h"
#include "code_report.h"
#include "file_param_info.h"
#include "http_util.h"
#include "ld_log.h"
#include "network_config.h"
#include "path_util.h"
#include "remote_map_manager.h"
#include "status_manager_service.h"
#include "time_uuid.h"
#include "ld_ble_protocol.h"
#include "model_manager.h"
#include "app/app_config.h"
#include "network_config.h"
#include "map_status.h"
#include "ble_file_transfer.h"
#include "aws_iot_define.h"
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "platform_param.h"
#include "mqtt_client.h"
#include "navi_stat.h"
#include <filesystem>
#include "plan_manager.h"
#include "cloud_download_inf.h"
#include <unordered_set>
#include "map_area_json.h"
#include "rtk_manager.h"
#include <mutex>
#include <vector>
#include <algorithm>
#include <chrono>
#include <thread>
#include "lidar_data_collection_cloud_handle.h"
#include <future>
namespace fs = std::filesystem;

// remote_stream 配置文件路径（与 app_config.cpp 内 kRemoteStreamConfigFile 一致）
static constexpr const char* kRemoteStreamConfigFile = "/userdata/mp_data/remote_stream.yaml";

/// 根据 IoT 下发的 JSON 构建仅改 transport/ctl_* 瞬态字段的 AppConfig，其余字段从 yaml 现状读回
static remote_stream::AppConfig BuildCfgFromCmd(const nlohmann::json& j) {
  remote_stream::AppConfig cfg;
  cfg.Load();  // 先加载当前完整配置，保留 token/license 等非控制字段

  std::string action = j.value("action", "");
  if (action == "switch") {
    std::string transport = j.value("transport", "");
    if (!transport.empty()) cfg.transport_type = transport;
  }
  // auto_join 只读（人工调试入口），程序不写：拉起/下线意图经瞬态 ctl_action 传达，
  // AppController 按 req_id 边沿消费（switch/start → run_intent_，stop → 下线）。
  cfg.ctl_action = action;
  // 指令 req_id 回显（瞬态）：新后端 Init 完成后随 remote_stream_state 上报，
  // 前端一键连接据此精确确认「哪一条指令」切换完成（见 stream_pipeline.cpp ReportState）
  cfg.ctl_req_id = j.value("req_id", "");
  // query 不改 yaml，仅触发状态上报
  return cfg;
}

EventBusService::EventBusService() {
    // 初始化事件列表
    int32_t size_1 = sizeof(iot_events_list) / sizeof(int16_t);
    int32_t size_2 = event_map.size();
    int32_t size_3 = error_map.size();

    int32_t len = size_1 + size_2 + size_3;
    EV_ID monitor_event_list[len];

    int pos = 0;
    for (int i = 0; i < size_1; i++) {
        monitor_event_list[pos] = iot_events_list[i];
        pos++;
    }

    for (auto [key, value] : event_map) {
        // 注册事件
        monitor_event_list[pos] = key;
        pos++;
    }

    for (auto [key, value] : error_map) {
        // 注册事件
        monitor_event_list[pos] = key;
        pos++;
    }

    event_map_handle_ = {
        {EV_GPS_CONNECTED,          std::bind(&EventBusService::ev_rtk_connect_handle, this, std::placeholders::_1)},
        {EV_GPS_DISCONNECTED,       std::bind(&EventBusService::ev_rtk_disconnect_handle, this, std::placeholders::_1)},
        {EV_GPS_CONNECTING,         std::bind(&EventBusService::ev_rtk_disconnect_handle, this, std::placeholders::_1)},
        {EV_MS_UPDATA,              std::bind(&EventBusService::ev_mow_status_update_handle, this, std::placeholders::_1)},
        {EV_FIRMWARE_UPGRADE_DONE,  std::bind(&EventBusService::ev_firmware_upgrade_done_handle, this, std::placeholders::_1)},
        {EV_FIRMWARE_UPGRADE_FAIL,  std::bind(&EventBusService::ev_firmware_upgrade_fail_handle, this, std::placeholders::_1)},
        {EV_SET_TIMETACTICS_CHANGE, std::bind(&EventBusService::ev_appointment_task_change_handle, this, std::placeholders::_1)},
        {EV_UI_START,               std::bind(&EventBusService::ev_ui_start_handle, this, std::placeholders::_1)},
        {EV_UI_CUTTER_DONE,         std::bind(&EventBusService::ev_ui_cutter_done_handle, this, std::placeholders::_1)},
        {EV_FACTORY_RESET_START,  std::bind(&EventBusService::ev_factory_reset_handle, this, std::placeholders::_1)},
        {EV_ANTI_LOSS_POSE_UPDATE,  std::bind(&EventBusService::ev_anti_loss_pose_update_handle, this, std::placeholders::_1)},
        {EV_MOW_START,              std::bind(&EventBusService::ev_mow_start_handle, this, std::placeholders::_1)},
        {EV_CLEAN_NAVIMAP_DONE,     std::bind(&EventBusService::ev_clear_navi_map_handle, this, std::placeholders::_1)},
        {EV_CHARGER_LOCATION,       std::bind(&EventBusService::ev_changer_location_handle, this, std::placeholders::_1)},
        {EV_START_RECORD_REMOTE_FORBID_PATH,    std::bind(&EventBusService::ev_start_mapping_forbid_path_handle, this, std::placeholders::_1)},
        {EV_RECORD_REMOTE_FORBID_PATH_DONE,     std::bind(&EventBusService::ev_mapping_forbid_path_done_handle, this, std::placeholders::_1)},
        {EV_RECORD_REMOTE_FORBID_PATH_FAIL,     std::bind(&EventBusService::ev_mapping_forbid_path_fail_handle, this, std::placeholders::_1)},
        {EV_START_RECORD_REMOTE_CONTROL_PATH,   std::bind(&EventBusService::ev_start_mapping_remote_ctrl_path_handle, this, std::placeholders::_1)},
        {EV_RECORD_REMOTE_CONTROL_PATH_DONE,    std::bind(&EventBusService::ev_mapping_remote_ctrl_path_done_handle, this, std::placeholders::_1)},
        {EV_NAVI_CREATE_EBRIDGE_SUCCESS,        std::bind(&EventBusService::ev_mapping_remote_ctrl_path_done_handle, this, std::placeholders::_1)},
        {EV_RECORD_REMOTE_CONTROL_PATH_FAIL,    std::bind(&EventBusService::ev_mapping_remote_ctrl_path_fail_handle, this, std::placeholders::_1)},
        {EV_START_ACC_MAPPING,      std::bind(&EventBusService::ev_start_mapping_acc_handle, this, std::placeholders::_1)},
        {EV_STOP_ACC_MAPPING,       std::bind(&EventBusService::ev_stop_mapping_acc_handle, this, std::placeholders::_1)},
        {EV_REQ_SAVE_CLEAN_RECORD,  std::bind(&EventBusService::ev_req_save_mow_record_handle, this, std::placeholders::_1)},
        {EV_REMOTE_CLEAR_PATH_DONE, std::bind(&EventBusService::EvRemoteClearPathDoneHandle, this, std::placeholders::_1)},
        {EV_RECORD_REMOTE_CONTROL_PATH_CLOSE,       std::bind(&EventBusService::ev_mapping_remote_ctrl_colse_handle, this, std::placeholders::_1)},
        {EV_CONTINUE_RECORD_REMOTE_CONTROL_PATH,  std::bind(&EventBusService::ev_mapping_remote_ctrl_continue_handle, this, std::placeholders::_1)},
        {EV_FINISH_RECORD_REMOTE_CONTROL_PATH, std::bind(&EventBusService::ev_mapping_remote_ctrl_finish_handle, this, std::placeholders::_1)},
        {EV_ERROR_RTK_BASE_HAS_MOVED_OR_TILT,       std::bind(&EventBusService::ev_recv_rtk_base_handle, this, std::placeholders::_1)},
        {EV_ERROR_RTK_BASE_MOVE,  std::bind(&EventBusService::ev_recv_rtk_base_handle, this, std::placeholders::_1)},
        {EV_ERROR_RTK_BASE_SLOPE, std::bind(&EventBusService::ev_recv_rtk_base_handle, this, std::placeholders::_1)},
        {EV_VSLAM_FACTORY_ARUCO_RESULT, std::bind(&EventBusService::ev_vslam_factory_aruco_handle, this, std::placeholders::_1)},
        {EV_TIMER_NET_TIME_UPDATE, std::bind(&EventBusService::ev_recv_time_update_handle, this, std::placeholders::_1)},
        {EV_UPDATE_SYSTEM_TIME_DONE, std::bind(&EventBusService::ev_recv_time_update_handle, this, std::placeholders::_1)},
        {EV_AWS_IOT_CONNECT_SUCCEED, std::bind(&EventBusService::ev_aws_iot_connect_succeed_handle, this, std::placeholders::_1)},
        {EV_ERROR_CLEARCODE, std::bind(&EventBusService::ev_error_clearcode, this, std::placeholders::_1)},
        {EV_UI_SCREEN_ERROR_CLEAR, std::bind(&EventBusService::ev_error_clearcode, this, std::placeholders::_1)},
        {EV_FACTORY_RESET_SUCCESS, std::bind(&EventBusService::ev_factory_reset_success, this, std::placeholders::_1)},
        {EV_AWS_IOT_PUBLISH_TIMEOUT, std::bind(&EventBusService::ev_aws_publish_timeout, this, std::placeholders::_1)},     
        {EV_OTA_FIRMWARE_START, std::bind(&EventBusService::ev_ota_firmware_satrt, this, std::placeholders::_1)},     
        {EV_MOW_STATUS_CHANGE, std::bind(&EventBusService::ev_mow_status_change_handle, this, std::placeholders::_1)},
        {EV_MOW_PATH_ID_CHANGE, std::bind(&EventBusService::ev_mow_path_id_change_handle, this, std::placeholders::_1)},
        {EV_CLEAN_MODE_CMD_SUCCESS, std::bind(&EventBusService::ev_clean_mode_cmd_success_handle, this, std::placeholders::_1)},
        {EV_CLEAN_MODE_CMD_FAIL, std::bind(&EventBusService::ev_clean_mode_cmd_fail_handle, this, std::placeholders::_1)},
        {EV_MOWER_DEBUGGER_AREA_SET, std::bind(&EventBusService::ev_mower_debuger_area_set, this, std::placeholders::_1)},
        {EV_DEBUGER_FIRMWARE_DOWNLOAD_START, std::bind(&EventBusService::ev_download_firmware, this, std::placeholders::_1)},
        {EV_NAVI_MAP_LOAD_SUCCESS, std::bind(&EventBusService::ev_navi_map_load_success_handle, this, std::placeholders::_1)},
        {EV_NAVI_UPDATE_PARAM, std::bind(&EventBusService::ev_navi_update_param_handle, this, std::placeholders::_1)},
        {EV_NAVI_UPDATE_RIDABLE_BORDER_PARAM, std::bind(&EventBusService::ev_navi_update_ridable_border_param_handle, this, std::placeholders::_1)},
        {EV_DELETE_SUB_REGION_DONE, std::bind(&EventBusService::ev_delete_sub_region_done_handle, this, std::placeholders::_1)},
        {EV_ACTIVE_MOW_REGION, std::bind(&EventBusService::ev_active_mow_region_handle, this, std::placeholders::_1)},
        {EV_ACTIVE_MOW_AUTO_REGION, std::bind(&EventBusService::ev_active_mow_auto_region_handle, this, std::placeholders::_1)},
        {EV_USER_SHUTDOWN, std::bind(&EventBusService::ev_user_shutdown_handle, this, std::placeholders::_1)},
        {EV_SHUTDOWN, std::bind(&EventBusService::ev_user_shutdown_handle, this, std::placeholders::_1)},
        {EV_UI_BORAD_INFO_REQUEST, std::bind(&EventBusService::ev_ui_info_request_handle, this, std::placeholders::_1)},
        {EV_UPDATE_TRACK_POINT, std::bind(&EventBusService::ev_update_track_point_handle, this, std::placeholders::_1)},
        {EV_WORK_MODE_CHANGE, std::bind(&EventBusService::ev_work_mode_change_handle, this, std::placeholders::_1)},
        {EV_UPDATE_RTK_BASE_INFO, std::bind(&EventBusService::ev_update_rtk_base_info_handle, this, std::placeholders::_1)},
        {EV_NAVI_DUMP_GRASS_REMOVE_EID, std::bind(&EventBusService::ev_navi_dump_grass_remove_eid_handle, this, std::placeholders::_1)},
        {EV_LDSLAM_RELOC_PT_LACK, std::bind(&EventBusService::ev_lidar_data_collection_handle, this, std::placeholders::_1)},
        {EV_LDSLAM_QUAL_INIT_FAIL, std::bind(&EventBusService::ev_lidar_data_collection_handle, this, std::placeholders::_1)},
        {EV_LDSLAM_MAP_STATUS_ERR, std::bind(&EventBusService::ev_lidar_data_collection_handle, this, std::placeholders::_1)},
        {EV_LDSLAM_SENSOR_LIDAR_LESS, std::bind(&EventBusService::ev_lidar_data_collection_handle, this, std::placeholders::_1)},
        {EV_ERROR_LIDAR_FAILURE_TIMEOUT, std::bind(&EventBusService::ev_lidar_data_collection_handle, this, std::placeholders::_1)},
        {EV_NAVI_DUMP_GRASS_DISABLE_REGION,std::bind(&EventBusService::ev_navi_dump_grass_disable_region_handle, this, std::placeholders::_1)},
        {EV_NAVI_DUMP_GRASS_REMOVE_REGION,std::bind(&EventBusService::ev_navi_dump_grass_remove_region_handle, this, std::placeholders::_1)},
        {EV_REMOTE_STREAM_STATE, std::bind(&EventBusService::ev_remote_stream_state_handle, this, std::placeholders::_1)},
        {EV_REMOTE_STREAM_CTL, std::bind(&EventBusService::ev_remote_stream_ctl_handle, this, std::placeholders::_1)},
    };

    const EV_ID *event_list_ = monitor_event_list;
    event_bus_ptr_ = std::make_shared<EventBus>(event_list_, len);

    upload_obj_ = ModelManager::Instance()->CreateCloudStorageModel();
    LOGW("upload_obj_:%p", upload_obj_.get());
}

void EventBusService::SendTest() {
    // while (true)
    // {
    //     event_bus_ptr_->SendEvent(EV_FACTORY_RESET_START);
    //     std::this_thread::sleep_for(std::chrono::seconds(1));
    // }
}

void EventBusService::OnInit() {
    // std::thread(&EventBusService::SendTest, this).detach();
}

void EventBusService::StartMonitor() {
    std::thread(&EventBusService::MonitorThread, this).detach();
    std::thread(&EventBusService::MessageProcessThread, this).detach();
    MowerStatusHandle();
    SendEvent(EV_IOT_START);
    LOGD("EventBusService::StartMonitor, send EV_IOT_START");
}

int32_t EventBusService::SendEvent(EV_ID event_id, const void *data, int32_t data_len) {
    if (event_bus_ptr_) {
        return event_bus_ptr_->SendEvent(event_id, data, data_len);
    }
    return -1;
}

int32_t EventBusService::SendEvent(EV_ID event_id) {
    if (event_bus_ptr_) {
        return event_bus_ptr_->SendEvent(event_id);
    }
    return -1;
}

void EventBusService::MonitorThread() {
    if (event_bus_ptr_ == nullptr) {
        return;
    }
    char event_buffer[2048];
    while (is_monitor_thread_running_) {
        int32_t recv_len = event_bus_ptr_->WaitEvent(event_buffer, sizeof(event_buffer), 100);
        if (recv_len <= 0) {
            continue;
        }

        EvMsg msg(event_buffer, recv_len);
        if (msg.valid) {
            auto it = event_map.find(msg.id);
            if (it != event_map.end()) {
                LOGD("EV_ID:%d(%s),from:%s, report event_code:%d to app", msg.id, GetEventStr(msg.id), msg.from, it->second);
                int event_code = it->second;

                event_list_mtx_.lock();
                // 判断是否需要更新：检查事件码是否已在队列中
                bool need_update = ShouldUpdateEventCode(event_code);
                
                if (need_update) {
                    // 1. 把事件码加入到队列
                    event_list_.push(event_code);

                    // 2. 更新 event_code
                    DevModelStatus::event_code = event_code;
                    DevModelStatus::event_code_change = true;
                }
                event_list_mtx_.unlock();
            }
            
            it = error_map.find(msg.id);
            if (it != error_map.end()) {
                LOGD("EV_ID:%d(%s),from:%s, report err_code:%d to app", msg.id, GetEventStr(msg.id), msg.from, it->second);
                int err_code = it->second;
                
                error_list_mtx_.lock();
                // 判断是否需要更新：检查错误码是否已在队列中
                bool need_update = ShouldUpdateErrorCode(err_code);
                
                if (need_update) {
                    // 1. 把错误码加入到队列
                    error_list_.push(err_code);
                    
                    // 2. 更新 err_code
                    DevModelStatus::err_code = err_code;
                    DevModelStatus::err_code_change = true;
                }
                error_list_mtx_.unlock();
            }

            LOGD("EV_ID:%d(%s)", msg.id, GetEventStr(msg.id));
            auto handle_itor = event_map_handle_.find(msg.id);
            if (handle_itor != event_map_handle_.end()) {
                handle_itor->second(msg);
            }
        } else {
            LOGE("recv event msg incomplete,recv_len:%d,msg.id:%d,msg.from:%s,msg.data_len:%d", recv_len, msg.id, msg.from, msg.data_len);
        }
    }
}

void EventBusService::MessageProcessThread() {
    while (is_monitor_thread_running_) {
        std::queue<int> event_list;
        event_list_mtx_.lock();
        while (event_list_.empty() == false) {
            int code = event_list_.front();
            if (code != 0) {
                event_list.push(code);
            }
            event_list_.pop();
        }
        event_list_mtx_.unlock();

        while (event_list.empty() == false)
        {
            int code = event_list.front();
            SendDeviceCode("event", code);
            event_list.pop();
        }
        
        std::queue<int> error_list;
        error_list_mtx_.lock();
        while (error_list_.empty() == false) {
            int code = error_list_.front();
            if (code != 0) {
                error_list.push(code);
            }
            error_list_.pop();
        }
        error_list_mtx_.unlock();

        while (error_list.empty() == false)
        {
            int code = error_list.front();
            SendDeviceCode("error", code);
            error_list.pop();
        }

        SleepMs(50);
    }
}

bool EventBusService::ShouldUpdateErrorCode(int err_code) {
    // 检查错误码是否已在队列中，遍历队列中的所有元素
    std::queue<int> temp_queue = error_list_;
    while (!temp_queue.empty()) {
        int code = temp_queue.front();
        temp_queue.pop();
        if (code == err_code) {
            return false;  // 错误码已在队列中，不需要更新
        }
    }
    return true;  // 错误码不在队列中，需要更新
}

bool EventBusService::ShouldUpdateEventCode(int event_code) {
    std::queue<int> temp_queue = event_list_;
    while (!temp_queue.empty()) {
        int code = temp_queue.front();
        temp_queue.pop();
        if (code == event_code) {
            return false;  // 事件码已在队列中，不需要更新
        }
    }
    return true;  // 事件码不在队列中，需要更新
}

void EventBusService::SendDeviceCode(const std::string &code_type, int code) {
    ModelCloudStorage* rawPtr = upload_obj_.get();
    AwsS3::AwsS3Platform* derivedPtr = dynamic_cast<AwsS3::AwsS3Platform*>(rawPtr);
    if (derivedPtr) {
        derivedPtr->SendDeviceCode(code_type, code);
    }
}

void EventBusService::ev_rtk_connect_handle(EvMsg &msg) {
    ConnectedStatus::rtk_state = 1;
}

void EventBusService::ev_rtk_disconnect_handle(EvMsg &msg) {
    ConnectedStatus::rtk_state = 0;
}

void EventBusService::ev_mow_status_update_handle(EvMsg &msg) {
    MowerStatusHandle();
}

void EventBusService::MowerStatusHandle() {
    static ModUIBoardStatusFb prev_mow_status;
    ModUIBoardStatusFb mow_status;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_UI_BOARD_STATUS_FB, &mow_status);
    DevModelStatus::dev_model = (DevModelStatus::EU_DevModel)mow_status.MowerStatus;

    LOGD("EV_MS_UPDATA. prev mow_status:%d[%s] sub:%d[%s] ---> curr mow_status:%d[%s] sub:%d[%s] ...  ", 
        prev_mow_status.MowerStatus, DevModelStatus::modeToString((DevModelStatus::EU_DevModel)prev_mow_status.MowerStatus).c_str(), 
        prev_mow_status.sub_status,  MapStatus::MappingSubStateStr[(MOWER_SUB_STATUS)prev_mow_status.sub_status].c_str(),
        mow_status.MowerStatus, DevModelStatus::modeToString(DevModelStatus::dev_model()).c_str(), 
        mow_status.sub_status,  MapStatus::MappingSubStateStr[(MOWER_SUB_STATUS)mow_status.sub_status].c_str());

    if(prev_mow_status.MowerStatus ==  (int)DevModelStatus::EU_DevModel::MOW_BORDER && 
        DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::MOW_BORDER){
        // LOGI("********** quit mow_remote cutter");
        // DevModelStatus::mow_remote_cutter_ctl = 0;
        // DevModelStatus::mow_remote_cutter_height = 50;
        // DevModelStatus::mow_remote_flag = true;
    }
    if (DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::MAPPING) {
        auto map_handle = BusinessService::Instance()->GetMapHandle();
        if (map_handle) {
            map_handle->SetMappingCloseStatus(false);
            //map_handle->StopUploadMappingPathThread(); // 暂停的时候，dev_model是pause。这时候不能停止发送。
        }
    }

    MapStatus::MappingTask task = MapStatus::current_mapping_task();
    if ((prev_mow_status.MowerStatus != (int)DevModelStatus::EU_DevModel::MAPPING && 
        DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::MAPPING) || 
        task.mapping_sub_state != (MOWER_SUB_STATUS)mow_status.sub_status) {
        // 其他任务切到建图任务，,或者子状态改变，重新生成任务ID
        task.mapping_task_id = GetSystemTickMs();
    }
    task.mapping_sub_state = (MOWER_SUB_STATUS)mow_status.sub_status;
    task.mapping_type = (MS_SUB_TASK)mow_status.sub_task;

    if (prev_mow_status.MowerStatus == (int)DevModelStatus::EU_DevModel::MAPPING && 
        DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::MAPPING) {
        task.mapping_map_pending = 0;
    }
    if (prev_mow_status.MowerStatus == (int)DevModelStatus::EU_DevModel::REMOTE_CTRL && 
        DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::REMOTE_CTRL)
    {
        LOGD("-----------Remote Control Finished!------------------");
        // 遥控割草结束，参数恢复成默认值
        DevModelStatus::mow_remote_flag = true;
        DevModelStatus::mow_remote_cutter_ctl = 0;
        DevModelStatus::mow_remote_state = 0;   
        DevModelStatus::mow_remote_cutter_height = 50;
    }
    
    MapStatus::current_mapping_task = task;
    prev_mow_status = mow_status;
}

void EventBusService::ev_firmware_upgrade_done_handle(EvMsg &msg) {
    LOGI("**********ota upgrade done handle");
    DevModelStatus::update_ota_status(DevModelStatus::EU_OtaState::SUCCESS, 100);
    nlohmann::json ota_status_json = {{"ota_status", DevModelStatus::ota_status()}};
}

void EventBusService::ev_firmware_upgrade_fail_handle(EvMsg &msg) {
    LOGI("**********ota upgrade_fail handle");
    DevModelStatus::update_ota_state(DevModelStatus::EU_OtaState::FAILED);
    // OTA升级上报失败错误码；
    ModOtaProgressFb ota_upgrade_progress;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_OTA_PROGRESS_FB, &ota_upgrade_progress);   
    LOGD("sub_progress[%u] error_code[%d]",ota_upgrade_progress.sub_progress,ota_upgrade_progress.error_code);
    DevModelStatus::update_ota_error_code(ota_upgrade_progress.error_code);
    nlohmann::json ota_status_json = {{"ota_status", DevModelStatus::ota_status()}};
}

void EventBusService::ev_appointment_task_change_handle(EvMsg &msg) {
    LOGD("**********ev_appointment_task_change_handle");
    if (msg.data_len > 0) {
        time_t now_time = *(time_t *)(msg.data);
        PLAN_MANAGER_OBJ->AppointmentDisableOnceTask(now_time);
    }
}

void EventBusService::ev_ui_start_handle(EvMsg &msg) {
    if (1 == ConnectedStatus::iot_state()) { // 必须要连上IOT才能发下面的。
        if (ConnectedStatus::wifi_state() == 1) {
            SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
        }
        if (ConnectedStatus::bt_state() == 1) {
            SendEvent(EV_BT_CONNECTED);
        }
    }
    if (ConnectedStatus::net4g_state() == 1) {
        SendEvent(EV_4G_CONNECTED);
    }
}

void EventBusService::ev_ui_cutter_done_handle(EvMsg &msg) {
    DevParamInfo::fragment_collect_mow_count = DevShmObj::dev_cfg_shm.GetInt("mow_count", 1);
    DevParamInfo::fragment_collect_cutter_level = DevShmObj::dev_cfg_shm.GetInt("mow_cutter_level", 2);
    DevParamInfo::fragment_collect_mow_speed = DevShmObj::dev_cfg_shm.GetInt("mow_zig_zag_speed", 400);
    DevParamInfo::fragment_collect_path_space = DevShmObj::dev_cfg_shm.GetInt("mow_zig_zag_gap", 15);
    DevParamInfo::leaf_collect_mow_count = DevShmObj::dev_cfg_shm.GetInt("leaf_collect_count", 1);
    DevParamInfo::leaf_collect_cutter_level = DevShmObj::dev_cfg_shm.GetInt("leaf_collect_cutter_level", 2);
    DevParamInfo::leaf_collect_mow_speed = DevShmObj::dev_cfg_shm.GetInt("leaf_collect_zig_zag_speed", 400);
    DevParamInfo::leaf_collect_path_space = DevShmObj::dev_cfg_shm.GetInt("leaf_collect_zig_zag_gap", 15);
    DevParamInfo::grass_collect_mow_count = DevShmObj::dev_cfg_shm.GetInt("grass_collect_count", 1);
    DevParamInfo::grass_collect_cutter_level = DevShmObj::dev_cfg_shm.GetInt("grass_collect_cutter_level", 2);
    DevParamInfo::grass_collect_mow_speed = DevShmObj::dev_cfg_shm.GetInt("grass_collect_zig_zag_speed", 400);
    DevParamInfo::grass_collect_path_space = DevShmObj::dev_cfg_shm.GetInt("grass_collect_zig_zag_gap", 15);
    DevParamInfo::mow_mode = DevShmObj::dev_cfg_shm.GetInt("mow_mode", 0);
    DevParamInfo::cutter_height = DevShmObj::dev_cfg_shm.GetInt("cutter_height", 50);
    DevParamInfo::mow_head = DevShmObj::dev_cfg_shm.GetInt("mow_head", 0);
    DevParamInfo::rid_switch = DevShmObj::dev_cfg_shm.GetInt("mow_ride_border", 0);
    DevParamInfo::enable_adaptive_head = DevShmObj::dev_cfg_shm.GetInt("enable_adaptive_head", 0);
    DevParamInfo::nest_switch = DevShmObj::dev_cfg_shm.GetInt("nest_switch", 0);
}

void EventBusService::ev_factory_reset_handle(EvMsg &msg) {
    LOGD("**********ev_factory_reset_handle");
    DevParamInfo::start_factory_reset_ts_sec = GetCurrentTickSec();
    auto ctrl_handle = BusinessService::Instance()->GetCtrlHandle();
    if (ctrl_handle) {
        ctrl_handle->factory_reset();
    }
}

void EventBusService::ev_anti_loss_pose_update_handle(EvMsg &msg) {
    DevModelStatus::anti_loss_pose = *((ModAntiLossPose *)msg.data);
    DevModelStatus::change_anti_loss_pose();
}

void EventBusService::ev_mow_start_handle(EvMsg &msg) {
    DevModelStatus::mowing_status = {0, 0};
    DevModelStatus::mowing_status_changed = true;
}

void EventBusService::ev_clear_navi_map_handle(EvMsg &msg) {
    LOGI("***********************ev_clear_navi_map_handle");

    DevModelStatus::clean_mowing_status();
    ConnectedStatus::set_rtk_move_sta(0);

    // 重置配置文件地图信息
    RemoteMapManager::Instance()->DeleteMap();
    // 删除录制路径信息

    FileParamInfo::cur_used_map_id = "";
    FileParamInfo::has_uploaded_map_id = "";
    FileParamInfo::cur_used_path_id = "";
    FileParamInfo::has_uploaded_path_id = "";
    FileParamInfo::cur_used_area_id = "";
    FileParamInfo::has_uploaded_area_id = "";

    nlohmann::json j = {
        {"points", nlohmann::json::array()}
    };
    DevModelStatus::region_area = j.dump();

    FileParamInfo::sub_map_state = UPLOAD_NOT_NEEDED;
    FileParamInfo::sub_area_state = UPLOAD_NOT_NEEDED;

    PLAN_MANAGER_OBJ->DeleteMapPlanTask();
    LOGW("sub_map_state:%d,sub_area_state:%d", FileParamInfo::sub_map_state(), FileParamInfo::sub_area_state());
}

void EventBusService::ev_changer_location_handle(EvMsg &msg) {
    DevModelStatus::need_send_cur_path = true;
}

void EventBusService::ev_start_mapping_forbid_path_handle(EvMsg &msg) {
}

void EventBusService::ev_mapping_forbid_path_done_handle(EvMsg &msg) {
    LOGI("EventBusService Mapping: ev_mapping_forbid_path_done_handle===========");
    // BLE发送路径闭合事件
    auto map_handle = BusinessService::Instance()->GetMapHandle();
    if (map_handle) {
        map_handle->SendMappingPathClosed(2);
        map_handle->SendRemoteForbidComplete(); // xcy add.
    }
    // 加载禁区数据到文件
    if (RemoteMapManager::Instance()->LoadShmMapForbidToFile() == true) {
        EventBusService::Instance()->SendEvent(EV_ACTIVE_FORBID_AREA);
        if (RemoteMapManager::Instance()->BuildIotMapTarGz() == true) {
            MapAreaJson::MapAreaInfo map_area_info;
            RemoteMapManager::Instance()->GetMapAreaInfo(map_area_info);
            FileParamInfo::cur_used_area_id = map_area_info.area_id; // 避免上报的area_id与文件里的不一致；
            LOGD("FileParamInfo::cur_used_area_id = %s",FileParamInfo::cur_used_area_id().c_str());
            FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
        } else {
            LOGE("ev_mapping_forbid_path_done_handle build iot map tar gz failed");
        }
    }
}

void EventBusService::ev_mapping_forbid_path_fail_handle(EvMsg &msg) {
    LOGI("EventBusService Mapping: ev_mapping_forbid_path_fail_handle=======");
    FileParamInfo::cur_used_area_id = TimeUUID::generateUUID();
    LOGD("FileParamInfo::cur_used_area_id = %s",FileParamInfo::cur_used_area_id().c_str());
}

void EventBusService::ev_start_mapping_remote_ctrl_path_handle(EvMsg &msg) {
    LOGI("EventBusService Mapping: ev_start_mapping_remote_ctrl_path_handle=========");
}

    // 规控，建图时收到close
void EventBusService::ev_mapping_remote_ctrl_colse_handle(EvMsg& msg){
    LOGD("Mapping. recv EV_RECORD_REMOTE_CONTROL_PATH_CLOSE =========");
    auto map_handle = BusinessService::Instance()->GetMapHandle();
    if (map_handle) {
        map_handle->SendMapSubComplete(); // xcy add.
        map_handle->SetMappingCloseStatus(true);

        LOGD("**********ev_mapping_remote_ctrl_colse_handle");
        MapStatus::MappingTask task = MapStatus::current_mapping_task();
        task.mapping_map_pending = 1;
        MapStatus::current_mapping_task = task;
        LOGD("**********ev_mapping_remote_ctrl_colse_handle task:%d,pending:%d,task_id:%llu", task.mapping_type, task.mapping_map_pending, task.mapping_task_id);
    }
}

// 规控，建图时收到 continue
void EventBusService::ev_mapping_remote_ctrl_continue_handle(EvMsg& msg){
    LOGD("Mapping. recv EV_CONTINUE_RECORD_REMOTE_CONTROL_PATH =========");
    auto map_handle = BusinessService::Instance()->GetMapHandle();
    if (map_handle) {
        map_handle->SetMappingCloseStatus(false);
    }
}

// 规控，建图时收到 finish
void EventBusService::ev_mapping_remote_ctrl_finish_handle(EvMsg& msg)
{
    LOGD("Mapping. recv EV_FINISH_RECORD_REMOTE_CONTROL_PATH =========");
    auto map_handle = BusinessService::Instance()->GetMapHandle();
    if (map_handle) {
        map_handle->SetMappingCloseStatus(false);
    }
}

void EventBusService::ev_mapping_remote_ctrl_path_done_handle(EvMsg &msg) {
    LOGI("EventBusService Mapping: ev_mapping_remote_ctrl_path_done_handle=========");
    auto map_handle = BusinessService::Instance()->GetMapHandle();
    if (map_handle) {
        map_handle->SendMappingPathClosed(1);
        // FileParamInfo::sub_map_state = UPLOAD_IN_PROGRESS;
    }
    // 保存建图边缘路径
    std::string map_id;
    if (RemoteMapManager::Instance()->LoadShmMapDataToFile(map_id) && RemoteMapManager::Instance()->BuildIotMapTarGz()) {
        FileParamInfo::cur_used_map_id = map_id;
        FileParamInfo::cur_used_path_id = map_id;

        if (FileParamInfo::cur_used_map_id() != FileParamInfo::has_uploaded_map_id()) {
            FileParamInfo::sub_map_state = UPLOAD_IN_PROGRESS;
        } else {
            FileParamInfo::sub_map_state = UPLOAD_SUCCESS;
        }

        LOGD("ev_mapping_remote_ctrl_path_done_handle, bt_state:%d", ConnectedStatus::bt_state());
        // TODO:地图逻辑调整，地图闭合之后取消蓝牙主动发送地图文件，不一致的话app会蓝牙申请地图
        // if (ConnectedStatus::bt_state() == 1) {
        //     BLE_FILE_TRANSFER->StopSendMapFile();
        //     BLE_FILE_TRANSFER->StartSendMapFile();
        //     SleepMs(50);
        //     BLE_FILE_TRANSFER->StopSendBridgeFile();
        //     BLE_FILE_TRANSFER->StartSendBridgeFile();
        // }
    } else {
        FileParamInfo::cur_used_map_id = "";
        FileParamInfo::has_uploaded_map_id = "";
        FileParamInfo::cur_used_path_id = "";
        FileParamInfo::has_uploaded_path_id = "";
        FileParamInfo::cur_used_area_id = "";
        FileParamInfo::has_uploaded_area_id = "";
    }
}

void EventBusService::ev_mapping_remote_ctrl_path_fail_handle(EvMsg &msg) {
}

void EventBusService::ev_start_mapping_acc_handle(EvMsg &msg) {
}

void EventBusService::ev_stop_mapping_acc_handle(EvMsg &msg) {
}

void EventBusService::ev_req_save_mow_record_handle(EvMsg &msg) {
    LOGI("ev_req_save_mow_record_handle");
    if (msg.data_len > 0){
        ModMowRecordFb mow_record_fb = *(ModMowRecordFb *)(msg.data);
        auto record_cloud_obj = CloudFileService::Instance()->GetRecordCloudHandle();
        if (record_cloud_obj) {
            record_cloud_obj->SaveMowRecord(mow_record_fb);
        }
    }
}

void EventBusService::EvRemoteClearPathDoneHandle(EvMsg &msg) {
    LOGI("EvRemoteClearPathDoneHandle");
    auto map_handle = BusinessService::Instance()->GetMapHandle();
    if (map_handle) {
        map_handle->StartUploadMappingPathThread();
    }
}

void EventBusService::ev_recv_rtk_base_handle(EvMsg &msg) {
    LOGD("ev_recv_rtk_base_handle");
    ConnectedStatus::set_rtk_move_sta(1);
}

void EventBusService::ev_vslam_factory_aruco_handle(EvMsg &msg) {
    bool bflag = false;
    auto ctrl_handle = BusinessService::Instance()->GetCtrlHandle();
    if (ctrl_handle) {
        bflag = ctrl_handle->Get_factory_test_flag();
    }
    LOGD("ev_recv_rtk_base_handle bflag:%d ... ", bflag);
    if (bflag && (msg.data_len > 0)) {
        if (ctrl_handle) {
            ctrl_handle->Set_factory_test_flag(false);
        }

        ModProductInfoFb product_info_{0};
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_PRODUCT_INFO_FB, &product_info_);
        if (product_info_.is_use_rtk != 0) {
            ModVslamFactoryTestFb *data = (ModVslamFactoryTestFb *)(msg.data);
            LOGD("VslamFactoryTestFb: %d, %f, %f, %f, %f, %f, %f, %f, %f", data->status, data->err_dis[0], data->err_dis[1], data->err_dis[2], data->err_dis[3],
                 data->err_angle[0], data->err_angle[1], data->err_angle[2], data->err_angle[3]);

            nlohmann::json vslamTest;
            vslamTest["status"] = data->status;
            vslamTest["err_dis"] = nlohmann::json::array(); // 初始化一个空数组
            vslamTest["err_angle"] = nlohmann::json::array();
            for (int i = 0; i < 4; i++) {
                vslamTest["err_dis"].push_back(data->err_dis[i]);
                vslamTest["err_angle"].push_back(data->err_angle[i]);
            }
            auto ble_obj = ModelManager::Instance()->BleModel();
            if (ble_obj) {
                std::string json_string = vslamTest.dump();
                ble_obj->PubData(LD_BLE_CMD_ALGORITHM_FACTORY_TEST, (char *)json_string.c_str(), json_string.size());
            }
        }
        if (product_info_.is_use_lidar != 0) {
            ModLSlamFactoryTestFb *data = (ModLSlamFactoryTestFb *)(msg.data);
            LOGI("%d, %f, %f, %f, %f, %f, %f, %f", data->status, data->error_radius, data->error_x, data->error_y, data->direction_z,
                data->inliers_weight_ratio,data->surface_distance,data->surface_distance_rmse);
            nlohmann::json lslamTest;
            lslamTest["status"] = data->status;
            lslamTest["error_radius"] = data->error_radius;
            lslamTest["error_x"] = data->error_x;
            lslamTest["error_y"] = data->error_y;
            lslamTest["direction_z"] = data->direction_z;
            lslamTest["inliers_weight_ratio"] = data->inliers_weight_ratio;
            lslamTest["surface_distance"] = data->surface_distance;
            lslamTest["surface_distance_rmse"] = data->surface_distance_rmse;

            auto ble_obj = ModelManager::Instance()->BleModel();
            if (ble_obj) {
                std::string json_string = lslamTest.dump();
                ble_obj->PubData(LD_BLE_CMD_ALGORITHM_FACTORY_TEST, (char *)json_string.c_str(), json_string.size());
            }
        }
    }
}

void EventBusService::ev_recv_time_update_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_recv_time_update_handle");
    StatusManagerService::Instance()->ReqIOTAllProps();
    StatusManagerService::Instance()->ReqUpdateAllStatus();
}

void EventBusService::ev_error_clearcode(EvMsg& msg){
    LOGD("EventBusService::ev_error_clearcode");
    DevModelStatus::err_code = 0;
    DevModelStatus::err_code_change = true;
}

void EventBusService::ev_factory_reset_success(EvMsg& msg){
    LOGD("EventBusService::ev_factory_reset_success");
    // 恢复出厂设置成功。要改pin。防止在机器重启前被连接上。
    // DevParamInfo::dev_pin = 0;
    // EventBusService::Instance()->SendEvent(EV_SAVE_CONFIG_TO_NVS);
    // auto ble_obj = ModelManager::Instance()->BleModel();
    // if (ble_obj) {
    //     ble_obj->Stop();
    // }
}

void EventBusService::ev_aws_iot_connect_succeed_handle(EvMsg &msg) {

    NET_MODE mode = NETWORK_CONFIG->GetNetMode();
    LOGD("aws-iot connect success, ev_aws_iot_connect_succeed_handle netMode:%d(1-STA 2-4G 3-AP)", (int)mode);
    StatusManagerService::Instance()->ReqIOTAllProps();
}

void EventBusService::ev_aws_publish_timeout(EvMsg &msg) {
    // 失败三次重连。在 task_execute 已经处理了
}

void EventBusService::ev_ota_firmware_satrt(EvMsg &msg) {
    LOGD("EventBusService::ev_ota_firmware_satrt ");
    DevModelStatus::update_ota_state(DevModelStatus::EU_OtaState::UPGRADING);
}

void EventBusService::ev_mow_status_change_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_mow_status_change_handle");
    if (msg.data_len > 0) {
        std::pair<int, int> mow_status_pair = *(std::pair<int, int> *)(msg.data);
        int type = mow_status_pair.first;
        switch (type)
        {
        case MOW_TOTAL:
            DevModelStatus::update_mow_full_state(mow_status_pair.second);
            break;
        case MOW_AREA:
            DevModelStatus::update_mow_zone_state(mow_status_pair.second);
            break;
        case MOW_POINT:
            DevModelStatus::update_mow_point_state(mow_status_pair.second);
            break;
        case MOW_BORDER:
            DevModelStatus::update_mow_border_state(mow_status_pair.second);
            break;
        case MOW_AUTO_ZONE:
            DevModelStatus::update_mow_region_state(mow_status_pair.second);
            break;
        case MOW_CHARGER_REGION:
            DevModelStatus::update_mow_nest_state(mow_status_pair.second);
            break;
        default:
            break;
        }
    }
}

void EventBusService::ev_mow_path_id_change_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_mow_path_id_change_handle");
    if (msg.data_len > 0) {
        std::pair<int, uint64_t> mow_path_id_pair = *(std::pair<int, uint64_t> *)(msg.data);
        int type = mow_path_id_pair.first;
        LOGD("EventBusService::ev_mow_path_id_change_handle type:%d, path_id:%llu", type, mow_path_id_pair.second);
        if (type < NaviSubMode::NAVI_MOW_MAX) {
            DevModelStatus::pathid_type_map_mutx.lock();
            DevModelStatus::pathid_type_map.insert({mow_path_id_pair.second,type}); //将path与task_type关联；
            DevModelStatus::pathid_type_map_mutx.unlock();
        }
        PathUtil::Instance()->SetNewPathid(mow_path_id_pair.second);
        
        switch (type)
        {
        case NaviSubMode::NAVI_MOW_TOTAL:
            DevModelStatus::update_mow_full_path_id(mow_path_id_pair.second);
            break;
        case NaviSubMode::NAVI_MOW_AREA:
            DevModelStatus::update_mow_zone_path_id(mow_path_id_pair.second);
            break;
        case NaviSubMode::NAVI_MOW_TARGET:
            DevModelStatus::update_mow_point_path_id(mow_path_id_pair.second);
            break;
        case NaviSubMode::NAVI_MOW_RIDE_ON_BORDER:
            DevModelStatus::update_mow_border_path_id(mow_path_id_pair.second);
            break;
        case NaviSubMode::NAVI_MOW_REGION:
            DevModelStatus::update_mow_region_path_id(mow_path_id_pair.second);
            break;
        case NaviSubMode::NAVI_MOW_CHARGER_REGION://意铭表示这个任务不会发EV_MOW_PATH_ID_CHANGE；
            DevModelStatus::update_mow_nest_path_id(mow_path_id_pair.second);
            break;
        case NaviSubMode::NAVI_FREE_CONTROL_MODE: // 意铭表示这个情况实际path_id不会变，但是会发EV_MOW_PATH_ID_CHANGE事件告诉iot此时的path_id；
            DevModelStatus::update_mow_remote_path_id(mow_path_id_pair.second);
            break;
        default:
            break;
        }
    }
}

void EventBusService::ev_mower_debuger_area_set(EvMsg& msg) {
    LOGD("EventBusService::ev_mower_debuger_area_set");
    if (msg.data_len > 0)
    {
        auto protocol_covert_ptr = std::make_shared<Protocol::ProtocolCovert>();
        auto itor = Protocol::protocol_map.find("area_set");
        if (itor == Protocol::protocol_map.end()) 
        {
            LOGE("Protocol::protocol_map can not find [area_set]!");
            return;
        }

        auto iot_cmd = itor->second;
        char tmp_data[1024 * 5] = {0};
        if (msg.data_len > (int32_t)sizeof(tmp_data))
        {
            LOGE("msg.data_len[%d] > tmp_data size!");
            return;
        }

        memcpy(tmp_data,msg.data,msg.data_len);
        LOGD("msg.data_len[%d] msg.data[%s]",msg.data_len,tmp_data);
        
        LDCtrlCmd::ProtocolAnyType protocol_data;
        bool bRet = protocol_covert_ptr->CovertToProtocolData(iot_cmd, Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON,
                                                               (const char *)tmp_data, msg.data_len, protocol_data);
        if (!bRet) {
            // 协议转换失败
            LOGE("protocol cmd[area_set] covert failed");
            return;
        }

        auto exec_func = [&](auto &&arg) {    
            int ret = BusinessService::Instance()->exec_handle(arg);
            // 回复响应
            // nlohmann::json root_json = {{"state", {{"reported", {{"cmd", "area_set"}, {"state", ret}}}}}};
            // auto str_state = root_json.dump();    
            MowerDebugerAreaSet str_state = {0};
            str_state.state = ret;
            event_bus_ptr_->SendEvent(EV_MOWER_DEBUGGER_AREA_SET_RESPONSE,&str_state,sizeof(str_state));
        };
        std::visit(exec_func, protocol_data);
    }
}

void EventBusService::ev_download_firmware(EvMsg& msg) {
    LOGD("EventBusService::ev_down_firmware sizeof(DownLoadFile)[%lu] msg.data_len[%d]",sizeof(DownLoadFile),msg.data_len);
    CloudDownloadInf cloud_download_inf;
    if (msg.data_len > 0){
        DownLoadFile *file = (DownLoadFile *)msg.data;
        LOGD("file_url[%s] file_path[%s] flag_str[%s] timeout_sec[%d]",file->file_url,file->file_path,file->flag_str,file->timeout_sec);
        // URL 校验
        if (file->file_url[0] == '\0') {
            LOGE("file_url error start!");
            return;
        }
        size_t len = strnlen(file->file_url, sizeof(file->file_url));
        if (len >= sizeof(file->file_url)) { // 未终止或超长
            LOGE("file_url len error! len[%lu]",len);
            return;          
        }
        /* 1. 协议白名单 */
        if (!(strncmp(file->file_url, "http://", 7) == 0 || strncmp(file->file_url, "ftp://", 6) == 0)) { //这里是内部上位机使用，使用http不存在安全风险；
            LOGE("file_url must start with [http://] or [ftp://]!");
            return;
        }
        /* 2. 禁止目录跳转与空格 */
        if (strstr(file->file_url, "..") != NULL || strchr(file->file_url, ' ') != NULL) {
            LOGE("file_url must not has [..] or [ ]!");
            return;
        }
        /* 3. 字符白名单 */
        for (size_t i = 0; i < len; ++i) { // 字符只允许 字母数字 - . / _ :
            char c = file->file_url[i];
            if (!isalnum((unsigned char)c) && c != '-' && c != '.' && c != '/' && c != '_' && c != ':') {
                LOGE("file_url error! c[%s]",&c);
                return;
            }      
        }

        // 文件路径校验
        if (file->file_path[0] != '/') { // 必须绝对路径
            LOGE("file_path must start with [/]!");
            return;
        }
        len = strnlen(file->file_path, sizeof(file->file_path));
        if (len >= sizeof(file->file_path)) { // 未终止或超长
            LOGE("file_path len error! len[%lu]",len);
            return;          
        }
        /* 1. 禁止目录跳转 */
        if (strstr(file->file_path, "..") != NULL) {
            LOGE("file_path must not has [..]!");
            return;            
        }
        /* 2. 字符白名单（Linux 文件名合法字符）无 ..、无空格、无控制字符*/
        for (size_t i = 0; i < len; ++i) {
            char c = file->file_path[i];
            if (!isalnum((unsigned char)c) && c != '-' && c != '_' && c != '/' && c != '.') {
                LOGE("file_path error! c[%s]",&c);
                return;                
            }
        }
    
        std::string download_param = "";
        if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
            S3Protocol::DownLoadFileRequest s3_download_file_request;
            s3_download_file_request.url = file->file_url;
            s3_download_file_request.file_path = file->file_path;
            s3_download_file_request.is_silent = 0;
            s3_download_file_request.category = "";
            download_param = nlohmann::json(s3_download_file_request).dump();
        }

        if (download_param.empty()) {
            LOGE("download_param is empty!");
            return;
        }
        
        int download_progress = 0;
        std::string str_root_dir = std::filesystem::path(std::string(file->file_path)).parent_path().string(); 
        LOGD("ev_download_firmware str_root_dir[%s]",str_root_dir.c_str());
        if (!fs::exists(str_root_dir)) {
            fs::create_directories(str_root_dir);
        }

        if (FileUtils::CreateEmptyFile(file->file_path)) {
            if(!cloud_download_inf.StartDownLoad(download_param, [&](int progress){
                progress = progress >= 100 ? 100 : progress;
                if (progress % 2 == 0 && progress != download_progress) {
                    LOGD("download package progress  progress = %d%%", progress);
                    download_progress = progress;
                    SendEvent(EV_DEBUGER_FIRMWARE_DOWNLOAD_PROGRESS, &download_progress, sizeof(download_progress));
                }
            }, file->timeout_sec)){
                if (FileUtils::FileExist(file->file_path)) {
                    LOGD("Download[%s] success",file->file_path);
                    SendEvent(EV_DEBUGER_FIRMWARE_DOWNLOAD_SUCCESS);
                } else {
                    LOGD("Download[%s] fail",file->file_path);
                    SendEvent(EV_DEBUGER_FIRMWARE_DOWNLOAD_FAIL);               
                }
            }else{
                LOGD("Download fail");     
                SendEvent(EV_DEBUGER_FIRMWARE_DOWNLOAD_FAIL);    
            }
        } else {
            LOGE("ev_download_firmware FileUtils::CreateEmptyFile[%s] fail!",file->file_path);
        }
    }
}

void EventBusService::ev_clean_mode_cmd_success_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_clean_mode_cmd_success_handle");
    ReplyCleanMode(3);
}

void EventBusService::ev_clean_mode_cmd_fail_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_clean_mode_cmd_fail_handle");
    ReplyCleanMode(2);
}

void EventBusService::ReplyCleanMode(int ret) {
    LOGD("ReplyCleanMode. ret:%d", ret);
    auto ble = ModelManager::Instance()->BleModel();
    if (ble) {
        Json::Value root;
        root["state"] = ret;
        Json::FastWriter writer;
        std::string json_string = writer.write(root);
        ble->PubData(LdBleByteCmd::LD_BLE_CMD_CLEAN_MODE_CMD,
                             (char *)root.toStyledString().c_str(), root.toStyledString().size());
    }
    auto iot = ModelManager::Instance()->IotNetWorkModel();
    if (iot->IsConnected()) {
        const std::string cmd = "clean_mode_cmd";
        std::string msg = "{ \"cmd\": \"" + cmd + "\", \"state\" : " + std::to_string(ret) + ", \"generation\": 2}";
        iot->PushData(msg.c_str(), msg.size());
    }
}

void EventBusService::ev_navi_map_load_success_handle(EvMsg& msg) {
    std::string map_id;
    if (RemoteMapManager::Instance()->LoadShmMapDataToFile(map_id) && RemoteMapManager::Instance()->BuildIotMapTarGz()) {
        FileParamInfo::cur_used_map_id = map_id;
        FileParamInfo::cur_used_area_id = RemoteMapManager::Instance()->GetAreaId();
        FileParamInfo::cur_used_plan_id = PlanManager::Instance()->GetPlanId();
        LOGD("cur_used_area_id = %s cur_used_plan_id = %s",FileParamInfo::cur_used_area_id().c_str(),FileParamInfo::cur_used_plan_id().c_str());
        if (FileParamInfo::cur_used_area_id().empty() == false) {
            if (FileParamInfo::cur_used_area_id() != FileParamInfo::has_uploaded_area_id()) {
                FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
            } else {
                FileParamInfo::sub_area_state = UPLOAD_SUCCESS;
            }
        }
        if (FileParamInfo::cur_used_plan_id().empty() == false) {
            if (FileParamInfo::cur_used_plan_id() != FileParamInfo::has_uploaded_plan_id()) {
                FileParamInfo::sub_plan_state = UPLOAD_IN_PROGRESS;
            } else {
                FileParamInfo::sub_plan_state = UPLOAD_SUCCESS;
            }
        }
        if (FileParamInfo::cur_used_map_id() != FileParamInfo::has_uploaded_map_id()) {
            FileParamInfo::sub_map_state = UPLOAD_IN_PROGRESS;
        } else {
            FileParamInfo::sub_map_state = UPLOAD_SUCCESS;
        }

        // TODO:上面属性都没有变化时，依然要更新map_status_changed标志，让app重新拉取地图状态
        FileParamInfo::map_status_changed = true;
    }
}

void EventBusService::ev_navi_update_param_handle(EvMsg& msg){
    RemoteMapManager::Instance()->NaviUpdateParam();
}

void EventBusService::ev_navi_update_ridable_border_param_handle(EvMsg& msg){
    RemoteMapManager::Instance()->NaviUpdateRidableBorderParam();
}

void EventBusService::ev_delete_sub_region_done_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_delete_sub_region_done_handle");

    std::string map_id;
    if (RemoteMapManager::Instance()->LoadShmMapDataToFile(map_id) && RemoteMapManager::Instance()->BuildIotMapTarGz()) {
        FileParamInfo::cur_used_map_id = map_id;
        FileParamInfo::sub_map_state = UPLOAD_IN_PROGRESS;
    } else {
        FileParamInfo::cur_used_map_id = "";
        FileParamInfo::has_uploaded_map_id = "";
        FileParamInfo::cur_used_path_id = "";
        FileParamInfo::has_uploaded_path_id = "";
        FileParamInfo::cur_used_area_id = "";
        FileParamInfo::has_uploaded_area_id = "";
    }
}

void EventBusService::ev_active_mow_region_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_active_mow_region_handle");
    if (msg.data_len > 0) {
        std::vector<int> areas((int *)msg.data, (int *)msg.data + msg.data_len / sizeof(int));
        Json::Value emptyArray(Json::arrayValue);
        Json::Value new_active_area_array;
        new_active_area_array["id"] = emptyArray;
        for (auto area : areas) {
            new_active_area_array["id"].append(area);
        }
        LOGW("new_active_area_array:%s", new_active_area_array.toStyledString().c_str());
        DevModelStatus::active_area = new_active_area_array.toStyledString();
    }
}

void EventBusService::ev_active_mow_auto_region_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_active_mow_auto_region_handle");
    if (msg.data_len > 0) {
        std::string area_params(reinterpret_cast<const char*>(msg.data), msg.data_len);
        DevModelStatus::region_area = area_params;
    }
}

void EventBusService::ev_user_shutdown_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_user_shutdown_handle");
    DevModelStatus::dev_model = DevModelStatus::EU_DevModel::SHUTDOWN;
}

void EventBusService::ev_ui_info_request_handle(EvMsg& msg) {
    // LOGD("EventBusService::ev_ui_info_request_handle");
    nlohmann::json root;
    ConnectedStatus::get_all_status(root);
    
    ModBatteryFb bat;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
    nlohmann::json bat_json;
    bat_json["charge_status"] = bat.charge_status;
    // bat_level_ = (bat_mod.real_battery_level * 3 + 1) / 100 + 1;
    bat_json["battery_level"] = (bat.real_battery_level * 3 + 1) / 100 + 1;
    root["battery"] = bat_json; 

    nlohmann::json device_params;
    device_params["vision_sensitivity"] = DevParamInfo::pobctl_level();
    device_params["obstacle_level"] = DevParamInfo::pobctl_level();
    device_params["cutter_height"] = DevParamInfo::cutter_height();
    device_params["mow_count"] = DevParamInfo::mow_count();
    device_params["ride_line"] = DevParamInfo::rid_switch();
    device_params["mow_direction"] = DevParamInfo::mow_head();
    
    root["global_params"] = device_params;
    std::string str = root.dump();
    event_bus_ptr_->SendEvent(EV_UI_BORAD_INFO_RESPONSE,str.c_str(),str.size());
    // LOGI("network: EV_UI_BORAD_INFO_RESPONSE sent, SendEvent returned: %d", send_ret);
}

void EventBusService::ev_update_track_point_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_update_track_point_handle");
    FileParamInfo::need_upload_data_point = true;
}

void EventBusService::ev_work_mode_change_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_work_mode_change_handle");
    if (msg.data_len > 0) {
        uint8_t work_mode = *(uint8_t *)msg.data;
        LOGD("work_mode:%d", work_mode);
        DevParamInfo::work_mode = work_mode;
    }
}

void EventBusService::ev_update_rtk_base_info_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_update_rtk_base_info_handle");
    if (msg.data_len > 0) {
        uint64_t rtk_id = GetSystemTickMs();
        if (RTK_MANAGER_OBJ->BuildRtkFilePacket(msg.data, msg.data_len, rtk_id) == true) {
            LOGD("BuildRtkFilePacket success");
            FileParamInfo::rtk_id = rtk_id;
            FileParamInfo::rtk_state = UPLOAD_IN_PROGRESS;
        } else {
            LOGD("BuildRtkFilePacket fail");
        }
    }

    // // TODO:测试
    // uint64_t rtk_id = GetSystemTickMs();
    // std::vector<SatelliteRawInfo> satellite_info;
    // satellite_info.push_back({1, 1, 1, 1, 1});
    // satellite_info.push_back({2, 2, 2, 2, 2});
    // satellite_info.push_back({3, 3, 3, 3, 3});
    // satellite_info.push_back({4, 4, 4, 4, 4});
    // satellite_info.push_back({5, 5, 5, 5, 5});
    // satellite_info.push_back({6, 6, 6, 6, 6});
    // satellite_info.push_back({7, 7, 7, 7, 7});
    // satellite_info.push_back({8, 8, 8, 8, 8});
    // if (RTK_MANAGER_OBJ->BuildRtkFilePacket((uint8_t *)satellite_info.data(), satellite_info.size() * sizeof(SatelliteRawInfo), rtk_id) == true) {
    //     LOGD("BuildRtkFilePacket success");
    //     FileParamInfo::rtk_id = rtk_id;
    //     FileParamInfo::rtk_state = UPLOAD_IN_PROGRESS;
    // }
}

void EventBusService::ev_navi_dump_grass_remove_eid_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_navi_dump_grass_remove_eid_handle");
    if (msg.data_len > 0) {
        std::string str(reinterpret_cast<const char*>(msg.data), msg.data_len);
        nlohmann::json j = nlohmann::json::parse(str);
        LOGD("msg.data:%s",j.dump(2).c_str());
        std::vector<int> dump_grass_id = j["dump_grass_id"].get<std::vector<int>>();
        MapAreaJson::MapAreaInfo map_area_info;
        RemoteMapManager::Instance()->GetMapAreaInfo(map_area_info);
        for (auto itor : dump_grass_id) {
            int delete_id = itor;
            LOGD("=====================dump_grass_id[%d]",delete_id);
            for (auto target_element = map_area_info.dump_grass_areas.begin(); target_element != map_area_info.dump_grass_areas.end();) {
                auto target_id = target_element->id;
                if (target_id == delete_id) {
                    LOGD("===================== find dump_grass_id[%d] success!",delete_id);
                    // 删除倒草区对应的电子桥
                    if (target_element->eid >= 0) {
                        LOGD("===================== find dump_grass_id[%d] eid[%D] and delete success!",delete_id,target_element->eid);
                        nlohmann::json id_json;
                        std::vector<int> vec_id;
                        vec_id.push_back(target_element->eid);
                        id_json["id"] = vec_id;
                        std::string data_json = id_json.dump();
                        EventBusService::Instance()->SendEvent(EV_NAVI_DELETE_EBRIDGE, data_json.c_str(), data_json.size());
                        target_element->eid = -1;             
                    }
                }
                ++target_element;
            }
        }
        j = map_area_info;
        LOGD("====================SaveMapAreaInfo map_area_info[%s]",j.dump(2).c_str());
        RemoteMapManager::Instance()->SaveMapAreaInfo(map_area_info);
    }
}

void EventBusService::ev_remote_stream_state_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_remote_stream_state_handle");
    if (msg.data_len > 0) {
        std::string str(reinterpret_cast<const char*>(msg.data), msg.data_len);
        try {
            nlohmann::json j = nlohmann::json::parse(str);
            LOGD("remote_stream_state: %s", j.dump().c_str());
            DevModelStatus::remote_stream_state = j;
        } catch (const nlohmann::json::parse_error& e) {
            LOGE("ev_remote_stream_state_handle JSON parse error: %s", e.what());
        }
    }
}

void EventBusService::ev_remote_stream_ctl_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_remote_stream_ctl_handle");
    if (msg.data_len <= 0) return;

    std::string str(reinterpret_cast<const char*>(msg.data), msg.data_len);
    try {
        auto j = nlohmann::json::parse(str);
        std::string action = j.value("action", "");
        LOGI("收到 IoT 推流指令: action=%s transport=%s req_id=%s",
             action.c_str(), j.value("transport", "").c_str(), j.value("req_id", "").c_str());

        if (action == "query") {
            // query 不改 yaml，仅触发状态上报（pipeline 已有 OnConnected 等上报）
            LOGI("query 指令：仅触发状态上报，不修改配置");
            return;
        }

        // 回环守卫：下方 WriteConfig 成功后会发同 ID 副本事件唤醒 remote_stream，
        // 本 handle 会再次收到它 —— req_id 与刚处理过的相同 → 是自己的回声，跳过
        //（否则 WriteConfig → 发事件 → 再处理 → 再发事件 → 事件风暴死循环）。
        static std::string s_last_acked_req_id;
        std::string ev_req_id = j.value("req_id", "");
        if (!ev_req_id.empty() && ev_req_id == s_last_acked_req_id) {
            return;
        }

        // switch / start / stop：落 yaml 持久化，RemoteStreamService::PollingLoop 下轮 Reload 自然执行
        remote_stream::AppConfig new_cfg = BuildCfgFromCmd(j);
        if (remote_stream::WriteConfig(kRemoteStreamConfigFile, new_cfg)) {
            LOGI("remote_stream.yaml 已更新: transport=%s ctl_action=%s",
                 new_cfg.transport_type.c_str(), new_cfg.ctl_action.c_str());

            // 立即回执（带 req_id）：同方案再切（transport 不变）时 remote_stream
            // 不重启、无 Init 上报，前端 waitSwitchAck 收不到回执 → 10s 超时中止
            // （实测 BUG）。指令源（本进程）直接回执：transport 用指令目标、req_id
            // 原样回显，streaming 沿用已知值（webapp 端只校验 transport + req_id）。
            // remote_stream Reload/重启后仍会以真实状态覆盖上报，二者并存不冲突。
            nlohmann::json ack = {
                {"transport", j.value("transport", new_cfg.transport_type)},
                {"streaming", DevModelStatus::remote_stream_state().value("streaming", 0)},
                {"req_id", j.value("req_id", "")},
            };
            DevModelStatus::remote_stream_state = ack;
            LOGI("立即回执 remote_stream_state: %s", ack.dump().c_str());

            // 发副本事件唤醒 remote_stream 主循环：把 yaml 轮询 1s 粒度缩短到毫秒级
            // （AppController 订阅 EV_REMOTE_STREAM_CTL 后打断 1s 等待，立即 Reload）。
            // 同 ID 副本会被本 handle 再收到 → 上方 req_id 回环守卫跳过。
            if (event_bus_ptr_) {
                s_last_acked_req_id = ev_req_id;   // 登记回声 req_id（守卫比对）
                event_bus_ptr_->SendEvent(EV_REMOTE_STREAM_CTL,
                                          str.data(), static_cast<int32_t>(str.size()));
            }
        } else {
            LOGE("WriteConfig 失败: %s", kRemoteStreamConfigFile);
        }
    } catch (const nlohmann::json::parse_error& e) {
        LOGE("ev_remote_stream_ctl_handle JSON parse error: %s", e.what());
    }
}

void EventBusService::ev_lidar_data_collection_handle(EvMsg& msg) {
    // 常量定义
    const std::string points_bin_filepath = "/mnt/UDISK/PCD/points.bin";
    const std::string map_pcdbin_filepath = "/mnt/UDISK/PCD/ikdtree_map.pcdbin";
    const std::string belief_map_bin_filepath = "/mnt/UDISK/PCD/belief_map.bin";
    const std::string base_dir = "/mnt/UDISK/mp_data/lidar_data_collection";

    // 1. 前置检查
    if (msg.id == EV_ERROR_LIDAR_FAILURE_TIMEOUT) {
        if (!FileUtils::FileExist(belief_map_bin_filepath)) {
            LOGE("%s does not exist!", belief_map_bin_filepath.c_str());
            return;
        }
    } else {
        if (!FileUtils::FileExist(points_bin_filepath)) {
            LOGE("%s does not exist!", points_bin_filepath.c_str());
            return;
        }
        if (msg.id != EV_LDSLAM_SENSOR_LIDAR_LESS && msg.id != EV_LDSLAM_MAP_STATUS_ERR &&
            !FileUtils::FileExist(map_pcdbin_filepath)) {
            LOGE("%s does not exist!", map_pcdbin_filepath.c_str());
            return;
        }
    }

    // 2. 获取割草机状态和时间
    ModUIBoardStatusFb mow_status;
    ShmMod shm_mod_;
    shm_mod_.GetModByID(MOD_ID_UI_BOARD_STATUS_FB, &mow_status);
    std::string status = EnumToString((MowStatus)mow_status.MowerStatus);
    uint64_t now = GetSystemTick();
    struct tm* t = GetSystemLocalTime(now);

    // 3. 根据事件类型生成基础文件名
    char base_name[256] = {0};
    if (msg.id == EV_LDSLAM_SENSOR_LIDAR_LESS) {
        snprintf(base_name, sizeof(base_name), "%02d%02d%02d_%02d%02d%02d_%s_lidar_less_data_collection",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, status.c_str());
    } else if (msg.id == EV_LDSLAM_MAP_STATUS_ERR) {
        snprintf(base_name, sizeof(base_name), "%02d%02d%02d_%02d%02d%02d_%s_map_status_err_data_collection",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, status.c_str());
    } else if (msg.id == EV_ERROR_LIDAR_FAILURE_TIMEOUT) {
        snprintf(base_name, sizeof(base_name), "%02d%02d%02d_%02d%02d%02d_%s_belief_map_data_collection",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, status.c_str());
    } else {
        snprintf(base_name, sizeof(base_name), "%02d%02d%02d_%02d%02d%02d_%s_lidar_data_collection",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, status.c_str());
    }

    std::thread([this, base_name, status, base_dir, 
                 points_bin_filepath, map_pcdbin_filepath, 
                 belief_map_bin_filepath, msg_id = msg.id]() {
        // 4. 创建临时工作目录
        std::string work_dir = base_dir + "/" + base_name;
        if (!FileUtils::CreateDir(work_dir)) {
            LOGE("Create dir[%s] failed!", work_dir.c_str());
            return;
        }

        if (msg_id == EV_ERROR_LIDAR_FAILURE_TIMEOUT) {
            std::string belief_map_bin_target = work_dir + "/belief_map.bin";
            if (!fs::exists(belief_map_bin_filepath)) {
                LOGE("belief_map_bin disappeared before copy");
                FileUtils::RemoveDir(work_dir);
                return;
            }
            char cp_cmd[512] = {0};
            snprintf(cp_cmd, sizeof(cp_cmd), "cp %s %s", belief_map_bin_filepath.c_str(), belief_map_bin_target.c_str());
            int ret = system(cp_cmd);
            if (ret != 0) {
                LOGE("Copy belief_map_bin failed with cp command, ret=%d, cmd=%s", ret, cp_cmd);
                FileUtils::RemoveDir(work_dir);
                return;
            }
        } else {
            // 5. 复制点云文件
            std::string points_target = work_dir + "/points.bin";
            if (!fs::exists(points_bin_filepath)) {
                LOGE("points.bin disappeared before copy");
                FileUtils::RemoveDir(work_dir);
                return;
            }
            char cp_cmd[512] = {0};
            snprintf(cp_cmd, sizeof(cp_cmd), "cp %s %s", points_bin_filepath.c_str(), points_target.c_str());
            int ret = system(cp_cmd);
            if (ret != 0) {
                LOGE("Copy points.bin failed with cp command, ret=%d, cmd=%s", ret, cp_cmd);
                FileUtils::RemoveDir(work_dir);
                return;
            }

            // 6. 可选复制地图文件
            if (msg_id != EV_LDSLAM_SENSOR_LIDAR_LESS && msg_id != EV_LDSLAM_MAP_STATUS_ERR) {
                std::string map_target = work_dir + "/ikdtree_map.pcdbin";
                if (!fs::exists(map_pcdbin_filepath)) {
                    LOGE("map file disappeared before copy");
                    FileUtils::RemoveDir(work_dir);
                    return;
                }
                memset(cp_cmd, 0, sizeof(cp_cmd));
                snprintf(cp_cmd, sizeof(cp_cmd), "cp %s %s", map_pcdbin_filepath.c_str(), map_target.c_str());
                ret = system(cp_cmd);
                if (ret != 0) {
                    LOGE("Copy map file failed with cp command, ret=%d, cmd=%s", ret, cp_cmd);
                    fs::remove_all(work_dir);
                    return;
                }
            }
        }
        
        // 7. 打包压缩
        std::string zip_file = base_dir + "/" + base_name + ".zip.gz";
        char cmd[512] = {0};
        snprintf(cmd, sizeof(cmd), "tar -zcvf %s -C %s .", zip_file.c_str(), work_dir.c_str());
        int ret = system(cmd);
        if (ret != 0) {
            LOGE("Tar command failed, ret=%d, cmd=%s", ret, cmd);
            FileUtils::RemoveDir(work_dir);
            return;
        }

        // 8. 清理临时目录
        FileUtils::RemoveDir(work_dir);
        LOGD("Generated lidar data package: %s", zip_file.c_str());
        
        // 9. 上传处理（调用原有接口）
        std::string system_version = DevParamInfo::fw_version.system_version;
        LidarDataCollectionCloudHandle::GetInstance().HandleLidarDataCollection(system_version, base_dir);
    }).detach();
    // ========== 异步任务开始，函数立即返回 ==========
}

void EventBusService::ev_navi_dump_grass_disable_region_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_navi_dump_grass_disable_region_handle");
    if (msg.data_len > 0) {
        std::string str(reinterpret_cast<const char*>(msg.data), msg.data_len);
        nlohmann::json j = nlohmann::json::parse(str);
        LOGD("msg.data:%s",j.dump(2).c_str());
        std::vector<int> dump_grass_id = j["dump_grass_id"].get<std::vector<int>>();
        MapAreaJson::MapAreaInfo map_area_info;
        RemoteMapManager::Instance()->GetMapAreaInfo(map_area_info);
        for (auto itor : dump_grass_id) {
            int disable_id = itor;
            LOGD("=====================dump_grass_id[%d]",disable_id);
            for (auto target_element = map_area_info.dump_grass_areas.begin(); target_element != map_area_info.dump_grass_areas.end();) {
                auto target_id = target_element->id;
                if (target_id == disable_id) {
                    LOGD("===================== find dump_grass_id[%d] disable success!",disable_id);
                    // 失效对应的倒草区
                    // target_element->disable = true;
                    target_element->disable = !target_element->disable;// 应规控要求，这里进行取反操作；
                }
                ++target_element;
            }
        }
        j = map_area_info; 
        LOGD("====================SaveMapAreaInfo map_area_info[%s]",j.dump(2).c_str());
        char area_time_str[32] = {0};
        uint64_t now = GetSystemTick();
        tm *t = GetSystemLocalTime(now);
        snprintf(area_time_str, sizeof(area_time_str), "%02d%02d%02d%02d%02d%02d",
                t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                t->tm_hour, t->tm_min, t->tm_sec);
        map_area_info.area_id = std::string(area_time_str);

        LOGD("====================SaveMapAreaInfo map_area_info[%s]",j.dump(2).c_str());
        if (RemoteMapManager::Instance()->SaveMapAreaInfo(map_area_info) < 0) {
            LOGE("SaveMapAreaInfo failed!!!");
            return;
        }
        EventBusService::Instance()->SendEvent(EV_APP_UPDATE_DUMP_AREA); 
        if (RemoteMapManager::Instance()->BuildIotMapTarGz() == true) {
            FileParamInfo::cur_used_area_id = map_area_info.area_id;
            LOGD("FileParamInfo::cur_used_area_id = %s", FileParamInfo::cur_used_area_id().c_str());
            FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
        } else {
            LOGE("ev_navi_dump_grass_disable_region_handle build iot map tar gz failed");
        }   
    }
}

void EventBusService::ev_navi_dump_grass_remove_region_handle(EvMsg& msg) {
    LOGD("EventBusService::ev_navi_dump_grass_remove_region_handle");
    if (msg.data_len > 0) {
        std::string str(reinterpret_cast<const char*>(msg.data), msg.data_len);
        nlohmann::json j = nlohmann::json::parse(str);
        LOGD("msg.data:%s",j.dump(2).c_str());
        std::vector<int> dump_grass_id = j["dump_grass_id"].get<std::vector<int>>();
        MapAreaJson::MapAreaInfo map_area_info;
        RemoteMapManager::Instance()->GetMapAreaInfo(map_area_info);
        for (auto itor : dump_grass_id) {
            int disable_id = itor;
            LOGD("=====================dump_grass_id[%d]",disable_id);
            for (auto target_element = map_area_info.dump_grass_areas.begin(); target_element != map_area_info.dump_grass_areas.end();) {
                auto target_id = target_element->id;
                if (target_id == disable_id) {
                    // 删除倒草区对应的电子桥
                    if (target_element->eid >= 0) {
                        LOGD("===================== find dump_grass_id[%d] eid[%D] and delete success!",disable_id,target_element->eid);
                        nlohmann::json id_json;
                        std::vector<int> vec_id;
                        vec_id.push_back(target_element->eid);
                        id_json["id"] = vec_id;
                        std::string data_json = id_json.dump();
                        EventBusService::Instance()->SendEvent(EV_NAVI_DELETE_EBRIDGE, data_json.c_str(), data_json.size());
                        target_element->eid = -1;             
                    } 
                    // 删除对应的倒草区
                    target_element = map_area_info.dump_grass_areas.erase(target_element);                   
                    LOGD("===================== find dump_grass_id[%d] remove success!",disable_id);
                } else {
                    ++target_element;
                }  
            }
        }
        j = map_area_info; 
        char area_time_str[32] = {0};
        uint64_t now = GetSystemTick();
        tm *t = GetSystemLocalTime(now);
        snprintf(area_time_str, sizeof(area_time_str), "%02d%02d%02d%02d%02d%02d",
                t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                t->tm_hour, t->tm_min, t->tm_sec);
        map_area_info.area_id = std::string(area_time_str);

        LOGD("====================SaveMapAreaInfo map_area_info[%s]",j.dump(2).c_str());
        if (RemoteMapManager::Instance()->SaveMapAreaInfo(map_area_info) < 0) {
            LOGE("SaveMapAreaInfo failed!!!");
            return;
        }
        EventBusService::Instance()->SendEvent(EV_APP_UPDATE_DUMP_AREA); 
        if (RemoteMapManager::Instance()->BuildIotMapTarGz() == true) {
            FileParamInfo::cur_used_area_id = map_area_info.area_id;
            LOGD("FileParamInfo::cur_used_area_id = %s", FileParamInfo::cur_used_area_id().c_str());
            FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
        } else {
            LOGE("ev_navi_dump_grass_remove_region_handle build iot map tar gz failed");
        }
    }
}
