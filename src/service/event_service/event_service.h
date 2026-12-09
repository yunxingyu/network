#pragma once

#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <map>
#include <queue>
#include <nlohmann/json.hpp>

#include "event_bus.h"
#include "event_def.h"
#include "aws_s3_platform.h"

class EventBusService
{
private:
    EventBusService();
public:
    ~EventBusService() {
        is_monitor_thread_running_ = false;
    }

    static EventBusService* Instance()
    {
        static EventBusService instance;
        return &instance;
    }

    void OnInit();

    /**
     * @brief 开启event_bus监听
     */
    void StartMonitor();

    /**
     * @brief 发送event事件
     * @param event_id 
     * @param data 
     * @param data_len 
     * @return int32_t 
     */
    int32_t SendEvent(EV_ID event_id, const void *data, int32_t data_len);

    /**
     * @brief 发送event事件
     * @param event_id 
     * @return int32_t 
     */
    int32_t SendEvent(EV_ID event_id);

    void SendTest();

private:
    void MonitorThread();

    void MessageProcessThread();

    /**
     * @brief 发送消息码
     * 
     * @param code_type 
     * @param code 
     */
    void SendDeviceCode(const std::string &code_type, int code);

    // rtk连接成功
    inline void ev_rtk_connect_handle(EvMsg& msg);

    // rtk断开连接
    inline void ev_rtk_disconnect_handle(EvMsg& msg);

    // 设备状态更新
    inline void ev_mow_status_update_handle(EvMsg& msg);

    // 固件升级成功
    inline void ev_firmware_upgrade_done_handle(EvMsg& msg);

    // 固件升级失败
    inline void ev_firmware_upgrade_fail_handle(EvMsg& msg);

    // 预约任务更新
    inline void ev_appointment_task_change_handle(EvMsg& msg);

    // ui启动
    inline void ev_ui_start_handle(EvMsg& msg);

    // 按键操作割草参数更改
    inline void ev_ui_cutter_done_handle(EvMsg& msg);

    // 恢复出厂设置
    inline void ev_factory_reset_handle(EvMsg& msg);

    // 防丢模式位置更新
    inline void ev_anti_loss_pose_update_handle(EvMsg& msg);

    // 任务开始
    inline void ev_mow_start_handle(EvMsg& msg);

    // 开始定点割草（携带作业区中心坐标）
    inline void ev_point_mow_start_handle(EvMsg& msg);

    // 地图删除
    inline void ev_clear_navi_map_handle(EvMsg& msg);
    
    // 设备充电桩上摆好位姿
    inline void ev_changer_location_handle(EvMsg& msg);

    // 规控，开始录制禁区
    inline void ev_start_mapping_forbid_path_handle(EvMsg& msg);

    // 规控，录制禁区完成
    inline void ev_mapping_forbid_path_done_handle(EvMsg& msg);

    // 规控，录制禁区失败
    inline void ev_mapping_forbid_path_fail_handle(EvMsg& msg);

    // 规控，开始录制遥控控制路径
    inline void ev_start_mapping_remote_ctrl_path_handle(EvMsg& msg);

    // 规控，录制遥控控制路径完成
    inline void ev_mapping_remote_ctrl_path_done_handle(EvMsg& msg);

    // 规控，录制遥控控制路径失败
    inline void ev_mapping_remote_ctrl_path_fail_handle(EvMsg& msg);

    // 规控，开始ACC
    inline void ev_start_mapping_acc_handle(EvMsg& msg);

    // 规控，ACC完成
    inline void ev_stop_mapping_acc_handle(EvMsg& msg);

    // 请求上报割草记录
    inline void ev_req_save_mow_record_handle(EvMsg& msg);

    // 规控，初始化完成
    inline void EvRemoteClearPathDoneHandle(EvMsg& msg);

    // 规控，建图时收到close
    inline void ev_mapping_remote_ctrl_colse_handle(EvMsg& msg);
    // 规控，建图时收到close
    inline void ev_mapping_remote_ctrl_continue_handle(EvMsg& msg);
    // 规控，建图时收到close
    inline void ev_mapping_remote_ctrl_finish_handle(EvMsg& msg);

    inline void ev_recv_rtk_base_handle(EvMsg& msg);

    inline void ev_vslam_factory_aruco_handle(EvMsg& msg);

    inline void ev_recv_time_update_handle(EvMsg& msg);
    inline void ev_aws_iot_connect_succeed_handle(EvMsg& msg);
    inline void ev_error_clearcode(EvMsg& msg);

    inline void ev_factory_reset_success(EvMsg& msg);

    inline void ev_aws_publish_timeout(EvMsg& msg);

    inline void ev_ota_firmware_satrt(EvMsg& msg);

    inline void ev_mow_status_change_handle(EvMsg& msg);

    inline void ev_mow_path_id_change_handle(EvMsg& msg);
    
    inline void ev_clean_mode_cmd_success_handle(EvMsg& msg);

    inline void ev_clean_mode_cmd_fail_handle(EvMsg& msg);

    inline void ev_mower_debuger_area_set(EvMsg& msg);

    inline void ev_download_firmware(EvMsg& msg);

    inline void ev_navi_map_load_success_handle(EvMsg& msg);

    inline void ev_navi_update_param_handle(EvMsg& msg);

    inline void ev_navi_update_ridable_border_param_handle(EvMsg& msg);
    // 删除子区域完成, 更新地图状态
    inline void ev_delete_sub_region_done_handle(EvMsg& msg);

    inline void ev_active_mow_region_handle(EvMsg& msg);
    inline void ev_active_mow_auto_region_handle(EvMsg& msg);

    inline void ev_user_shutdown_handle(EvMsg& msg);
    inline void ev_ui_info_request_handle(EvMsg& msg);
    inline void ev_update_track_point_handle(EvMsg& msg);
    inline void ev_update_rtk_base_info_handle(EvMsg& msg);
    inline void ev_navi_dump_grass_remove_eid_handle(EvMsg& msg);

    inline void ev_work_mode_change_handle(EvMsg& msg);
    inline void ev_lidar_data_collection_handle(EvMsg& msg);
    inline void ev_navi_dump_grass_disable_region_handle(EvMsg& msg);
    inline void ev_navi_dump_grass_remove_region_handle(EvMsg& msg);
    inline void ev_maintenance_check_4g_handle(EvMsg& msg);
    inline void ev_child_lock_change_handle(EvMsg& msg);
    inline void ev_maintenance_check_state_handle(EvMsg& msg);
    void upload_all_pending_files(const std::string& dir_path, const std::string& system_version);
    bool try_upload_lidar_file(const std::string& local_path, const std::string& remote_name,
                                const std::string& system_version, struct tm* t);
    // std::mutex lidar_upload_mutex_;

    /**
     * @brief 检查错误码是否在队列中
     * @param err_code 要检查的错误码
     * @return true 如果错误码不在队列中（需要更新），false 如果已在队列中（不需要更新）
     */
    bool ShouldUpdateErrorCode(int err_code);

    /**
     * @brief 检查事件码是否在队列中
     * @param event_code 要检查的事件码
     * @return true 如果事件码不在队列中（需要更新），false 如果已在队列中（不需要更新）
     */
    bool ShouldUpdateEventCode(int event_code);

    void ReplyCleanMode(int ret);

    void MowerStatusHandle();

private:
    bool is_monitor_thread_running_ {true};
    std::map<EV_ID, std::function<void(EvMsg&)>> event_map_handle_;
    std::shared_ptr<EventBus> event_bus_ptr_    {nullptr};
    std::shared_ptr<ModelCloudStorage> upload_obj_     {nullptr};

    std::queue<int> event_list_;
    std::queue<int> error_list_;
    std::mutex event_list_mtx_;
    std::mutex error_list_mtx_;
    std::mutex lidar_upload_mutex_;
    
};
