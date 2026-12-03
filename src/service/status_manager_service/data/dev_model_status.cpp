#include "dev_model_status.h"
#include "base64_encode.h"
#include "connect_status.h"
#include "carrier_io.h"
#include "data_common.h"
#include "data_protocol.h"
#include "dev_shm.h"
#include "ld_ble_protocol.h"
#include "model_manager.h"
#include <map>

namespace DevModelStatus {
    ParamMonitor<EU_DevModel> dev_model{EU_DevModel::IDLE};
    ParamMonitor<std::string> curpath{""};
    ParamMonitor<OtaStatus> ota_status{{EU_OtaState::NONE, 0}};
    ParamMonitor<MowingStatus> mowing_status{{0, 0}};
    ParamMonitor<bool> mowing_status_changed{false};

    ParamMonitor<bool> mow_remote_flag(false); 
    int mow_remote_cutter_height = 50;
    int mow_remote_cutter_ctl = 0;
    int mow_remote_state = 0;

    ParamMonitor<nlohmann::json> remote_stream_state{nlohmann::json::object()};

    ParamMonitor<bool> ota_status_changed{false};
    int ota_upgrade_type{0};

    // mow_task相关
    ParamMonitor<MowTask> mow_task{MowTask{}};
    ParamMonitor<int> mow_task_changed{0};
    ParamMonitor<Point> point_xy{Point{0, 0}};
    ParamMonitor<std::string> active_area {""};
    ParamMonitor<std::string> region_area {""};

    int elec{0};
    ParamMonitor<int> err_code{0};
    ParamMonitor<int> event_code{0};
    ParamMonitor<bool> event_code_change{false};
    ParamMonitor<bool> err_code_change{false};
    ModAntiLossPose anti_loss_pose{0, {0, 0}};
    ParamMonitor<bool> anti_loss_pose_change{false};

    ParamMonitor<std::string> url_prefix_current {""};

    std::mutex pathid_type_map_mutx;
    std::map<uint64_t,int> pathid_type_map;

    void update_battery(nlohmann::json &root_json); // 更新电池数据

    void get_anti_loss_pose(nlohmann::json &root_json); // 更新防丢位姿

    void change_anti_loss_pose() {
        if (anti_loss_pose_change()) {
            anti_loss_pose_change = false;
        } else {
            anti_loss_pose_change = true;
        }
    }

    bool need_send_cur_path{false};
    int32_t last_send_path_time = GetCurrentTickMs();

    bool curr_acc_aviable = false;

    void get_upgrading_status(nlohmann::json &root_json); // TODO: 获取固件升级进度
    void get_mowing_info();                               // TODO: 获取割草机信息
    void get_curPath(nlohmann::json &root_json);          // 更新当前路径

    void change_ota_status() {
        if (ota_status_changed) {
            ota_status_changed = false;
        } else {
            ota_status_changed = true;
        }
    }

    void on_mow_task_changed() {
        mow_task_changed = 1;
        LOGD("mow_task changed, triggering callback");
    }

    void on_ota_status_changed() {
        ota_status_changed = true;
        LOGD("ota_status changed, triggering callback");
    }

    // 便捷的ota_status更新函数
    void update_ota_state(EU_OtaState state) {
        OtaStatus status = ota_status();
        status.states = state;
        ota_status = status;
    }

    void update_ota_progress(int progress) {
        OtaStatus status = ota_status();
        status.progress = progress;
        ota_status = status;
    }

    void update_ota_status(EU_OtaState state, int progress) {
        OtaStatus status = ota_status();
        status.states = state;
        status.progress = progress;
        ota_status = status;
    }

    void update_ota_error_code(int8_t error_code) {
        OtaStatus status = ota_status();
        status.error_code = error_code;
        ota_status = status;
    }

    // 实现 modeToString 函数
    std::string modeToString(EU_DevModel mode) {
        nlohmann::json mode_json = mode;
        return mode_json.get<std::string>();
    }

    // 便捷的mow_task更新函数实现
    void update_mow_full_state(int state) {
        MowTask task = mow_task();
        task.mow_full.state = state;
        mow_task = task;
    }

    void update_mow_full_path_id(uint64_t path_id) {
        MowTask task = mow_task();
        task.mow_full.path_id = path_id;
        mow_task = task;
    }

    void update_mow_zone_state(int state) {
        MowTask task = mow_task();
        task.mow_zone.state = state;
        mow_task = task;
    }

    void update_mow_zone_path_id(uint64_t path_id) {
        MowTask task = mow_task();
        task.mow_zone.path_id = path_id;
        mow_task = task;
    }

    void update_mow_point_state(int state) {
        MowTask task = mow_task();
        task.mow_point.state = state;
        mow_task = task;
    }

    void update_mow_point_path_id(uint64_t path_id) {
        MowTask task = mow_task();
        task.mow_point.path_id = path_id;
        mow_task = task;
    }

    void update_mow_border_state(int state) {
        MowTask task = mow_task();
        task.mow_border.state = state;
        mow_task = task;
    }

    void update_mow_border_path_id(uint64_t path_id) {
        MowTask task = mow_task();
        task.mow_border.path_id = path_id;
        mow_task = task;
    }

    void update_mow_region_state(int state) {
        MowTask task = mow_task();
        task.mow_region.state = state;
        mow_task = task;
    }

    void update_mow_region_path_id(uint64_t path_id) {
        MowTask task = mow_task();
        task.mow_region.path_id = path_id;
        mow_task = task;
    }

    void update_mow_nest_state(int state) {
        MowTask task = mow_task();
        task.mow_nest.state = state;
        mow_task = task;
    }

    void update_mow_nest_path_id(uint64_t path_id) {
        MowTask task = mow_task();
        task.mow_nest.path_id = path_id;
        mow_task = task;
    }

    void update_mow_remote_state(int state) {
        MowTask task = mow_task();
        task.mow_remote.state = state;
        mow_task = task;
    }

    void update_mow_remote_path_id(uint64_t path_id) {
        MowTask task = mow_task();
        task.mow_remote.path_id = path_id;
        mow_task = task;
    }

    void update_point_xy(int x, int y) {
        Point point = point_xy();
        point.x = x;
        point.y = y;
        point_xy = point;
    }

    void on_init() {
        // 获取设备状态
        ModUIBoardStatusFb mow_status;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_UI_BOARD_STATUS_FB, &mow_status);
        dev_model.reset((DevModelStatus::EU_DevModel)mow_status.MowerStatus);
        
        // 注册mow_task变化回调
        mow_task.RegisterChangedCallback([](const MowTask& new_task) {
            on_mow_task_changed();
        });
        point_xy.RegisterChangedCallback([](const Point& new_point) {
            on_mow_task_changed();
        });
        
        // 注册ota_status变化回调
        ota_status.RegisterChangedCallback([](const OtaStatus& new_status) {
            on_ota_status_changed();
        });

        // App 电量取显示档位 battery_status：real_battery_level 是电量计瞬时值，
        // 充电时会被 OCV 回正拉低（MGA02 实测掉电），只用于调试，不用于显示
        ModBatteryFb bat;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
        if (CarrierIo::IsBatteryLevelValid(bat.battery_status)) {
            elec = bat.battery_status;
        }
    }

    void get_all_status(nlohmann::json &root_json) {
        nlohmann::json mode; // devlop分支协议
        mode["value"] = dev_model();
        mode["time"] = GetSystemTickMs();
        root_json.merge_patch({{"mode", mode}});
        get_acc_status(root_json, true);
        get_mowing_info(); // TODO: 获取割草机信息

        nlohmann::json mowing_time_josn;
        mowing_time_josn["value"] = mowing_status().mowing_time;
        mowing_time_josn["time"] = GetSystemTickMs();
        nlohmann::json mowing_area_json;
        mowing_area_json["value"] = mowing_status().mowing_area;
        mowing_area_json["time"] = GetSystemTickMs();

        root_json.merge_patch({{"mowing_time", mowing_time_josn}});
        root_json.merge_patch({{"mowing_area", mowing_area_json}});

        // 添加mow_task状态
        nlohmann::json mow_task_json = mow_task();
        mow_task_json["time"] = GetSystemTickMs();
        nlohmann::json point_xy_json = point_xy();
        mow_task_json["point_xy"] = point_xy_json;
        root_json.merge_patch({{"mow_task", mow_task_json}});

        {
            nlohmann::json ota_status_json = ota_status();
            ota_status_json["time"] = GetSystemTickMs();
            root_json.merge_patch({{"ota_status", ota_status_json}});
        }

        try {
            nlohmann::json active_area_json = nlohmann::json::parse(active_area());
            active_area_json["time"] = GetSystemTickMs();
            root_json.merge_patch({{"active_area", active_area_json}});
        } catch (nlohmann::json::exception &e) {
            root_json["active_area"]["id"] = nlohmann::json::array();
            root_json["active_area"]["time"] = GetSystemTickMs();
        }

        try {
            nlohmann::json region_area_json = nlohmann::json::parse(region_area());
            region_area_json["time"] = GetSystemTickMs();
            root_json.merge_patch({{"region_area", region_area_json}});
        } catch (nlohmann::json::exception &e) {
            root_json["region_area"]["points"] = nlohmann::json::array();
            root_json["region_area"]["time"] = GetSystemTickMs();
        }

        {
            ModBatteryFb bat;
            DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
            if (CarrierIo::IsBatteryLevelValid(bat.battery_status)) {
                elec = bat.battery_status;
            }
            nlohmann::json json_temp;
            json_temp["value"] = elec;
            json_temp["time"] = GetSystemTickMs();
            root_json.merge_patch({ {"elec", json_temp}});
        }
    
        {
            nlohmann::json json_temp;
            json_temp["value"] = event_code();
            json_temp["time"] = GetSystemTickMs();
            root_json.merge_patch({ {"event", json_temp} });
        }
    
        {
            nlohmann::json json_temp;
            json_temp["value"] = err_code();
            json_temp["time"] = GetSystemTickMs();
            root_json.merge_patch({ {"error", json_temp} });
        }
    
        {
            nlohmann::json s = remote_stream_state();
            s["time"] = GetSystemTickMs();
            root_json.merge_patch({{"remote_stream_state", s}});
        }

        get_anti_loss_pose(root_json);

        root_json.merge_patch({{"url_prefix_current", url_prefix_current()}});
    }

    void get_changed_status(nlohmann::json &root_json) {
        if (dev_model) {
            dev_model.reset();
            nlohmann::json mode; // devlop分支协议
            mode["value"] = dev_model();
            mode["time"] = GetSystemTickMs();
            root_json.merge_patch({{"mode", mode}});
        }
        get_upgrading_status(root_json);

        if (url_prefix_current) {
            root_json.merge_patch({{"url_prefix_current", url_prefix_current()}});
            url_prefix_current.reset();
        }
        

        // 检查mow_task变化
        if (mow_task_changed) {
            mow_task_changed.reset(0);
            nlohmann::json mow_task_json = mow_task();
            mow_task_json["time"] = GetSystemTickMs();
            nlohmann::json point_xy_json = point_xy();
            mow_task_json["point_xy"] = point_xy_json;
            root_json.merge_patch({{"mow_task", mow_task_json}});
        }

        {
            if (mowing_status_changed){
                mowing_status_changed.reset();
                nlohmann::json mowing_time_josn;
                mowing_time_josn["value"] = mowing_status().mowing_time;
                mowing_time_josn["time"] = GetSystemTickMs();
                nlohmann::json mowing_area_json;
                mowing_area_json["value"] = mowing_status().mowing_area;
                mowing_area_json["time"] = GetSystemTickMs();

                root_json.merge_patch({{"mowing_time", mowing_time_josn}});
                root_json.merge_patch({{"mowing_area", mowing_area_json}});
            } else {
                get_mowing_info();
                if (mowing_status) {
                    mowing_status.reset();

                    nlohmann::json mowing_time_josn;
                    mowing_time_josn["value"] = mowing_status().mowing_time;
                    mowing_time_josn["time"] = GetSystemTickMs();
                    nlohmann::json mowing_area_json;
                    mowing_area_json["value"] = mowing_status().mowing_area;
                    mowing_area_json["time"] = GetSystemTickMs();

                    root_json.merge_patch({{"mowing_time", mowing_time_josn}});
                    root_json.merge_patch({{"mowing_area", mowing_area_json}});
                }
            }
        }

        get_curPath(root_json);

        if(mow_remote_flag){
            mow_remote_flag = false;
            mow_remote_flag.reset();  

            MowTask task = mow_task();
            task.mow_remote.cutter_ctl = mow_remote_cutter_ctl;
            task.mow_remote.state = mow_remote_state;
            task.mow_remote.cutter_height = mow_remote_cutter_height;
            mow_task = task;
            LOGD("mow_remote_cutter_ctl[%d] mow_remote_state[%d] mow_remote_cutter_height[%d]",
                mow_remote_cutter_ctl,mow_remote_state,mow_remote_cutter_height);
            nlohmann::json mow_task_json = mow_task();
            root_json.merge_patch({{"mow_task", mow_task_json}});
            LOGI("mow_remote_flag true[update cutter_ctl] .......... ");
        }

        if (active_area) {
            active_area.reset();
            try {
                nlohmann::json active_area_json = nlohmann::json::parse(active_area());
                active_area_json["time"] = GetSystemTickMs();
                root_json.merge_patch({{"active_area", active_area_json}});
            } catch (nlohmann::json::exception &e) {
                root_json["active_area"]["id"] = nlohmann::json::array();
                root_json["active_area"]["time"] = GetSystemTickMs();
            }
        }

        if (region_area) {
            region_area.reset();
            try {
                nlohmann::json region_area_json = nlohmann::json::parse(region_area());
                region_area_json["time"] = GetSystemTickMs();
                root_json.merge_patch({{"region_area", region_area_json}});
            } catch (nlohmann::json::exception &e) {
                root_json["region_area"]["points"] = nlohmann::json::array();
                root_json["region_area"]["time"] = GetSystemTickMs();
            }
        }

        if (event_code_change) {
            event_code_change.reset(false);
            nlohmann::json json_temp;
            json_temp["value"] = event_code();
            json_temp["time"] = GetSystemTickMs();
            root_json.merge_patch({ {"event", json_temp} });
        }
    
        if (err_code_change) {
            err_code_change.reset(false);
            nlohmann::json json_temp;
            json_temp["value"] = err_code();
            json_temp["time"] = GetSystemTickMs();
            root_json.merge_patch({ {"error", json_temp} });
        }
        if (remote_stream_state) {
            remote_stream_state.reset();
            nlohmann::json s = remote_stream_state();
            s["time"] = GetSystemTickMs();
            root_json.merge_patch({{"remote_stream_state", s}});
        }
        update_battery(root_json);
        get_anti_loss_pose(root_json);
    }

    void get_upgrading_status(nlohmann::json &root_json) {
        // 静默升级不上保状态
        if (ota_upgrade_type == 1) {
            return;
        }
        
        if (dev_model() == EU_DevModel::OTA) {
            OtaStatus current_status = ota_status();
            ModOtaProgressFb ota_upgrade_progress;
            DevShmObj::dev_mod_shm.GetModByID(MOD_ID_OTA_PROGRESS_FB, &ota_upgrade_progress);
            if (current_status.progress != ota_upgrade_progress.total_progress) {
                LOGW("ota_status progress changed, progress:%d -> %d", current_status.progress, ota_upgrade_progress.total_progress);
                current_status.progress = ota_upgrade_progress.total_progress;
                ota_status = current_status; // 触发回调
            }
        }

        // 检查ota_status是否有变化
        if (ota_status) {
            ota_status.reset();
            nlohmann::json ota_status_json = ota_status();
            ota_status_json["time"] = GetSystemTickMs();
            root_json.merge_patch({{"ota_status", ota_status_json}});
            LOGD("ota_status changed, states:%d, progress:%d", static_cast<int>(ota_status().states), ota_status().progress);
        }
    }

    void get_mowing_info() {
        MowingStatus mowing_info = mowing_status();
        ModMowRecordFb mow_record_fb;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_MOW_RECORD, &mow_record_fb);

        if (mow_record_fb.mow_time - mowing_info.mowing_time >= 60 || (mow_record_fb.mow_time == 0 && mowing_info.mowing_time != 0) || ((int)mow_record_fb.mow_time < mowing_info.mowing_time)) {
            LOGD("mow_time change: last_time:%d, cur_time:%d", mowing_info.mowing_time, mow_record_fb.mow_time);
            mowing_info.mowing_time = mow_record_fb.mow_time;
        }
        mowing_info.mowing_area = mow_record_fb.mow_area;

        mowing_status = mowing_info;
    }

    void clean_mowing_status() {
        LOGI("clean_mowing_status() .......... ");
        MowingStatus mowing_info;
        mowing_info.mowing_time = 0;
        mowing_info.mowing_area = 0;
        mowing_status = mowing_info;
    }

    void get_acc_status(nlohmann::json &root_json, bool focus) {
        bool is_acc_aviable = true;
        if (dev_model() == EU_DevModel::MAPPING) {
            if (!PathUtil::Instance()->GetIfAccAvailable(is_acc_aviable)) {
                is_acc_aviable = false;
            }
        } else {
            is_acc_aviable = false;
        }

        if ((is_acc_aviable != curr_acc_aviable) || focus) {
            LOGI("focus:%d acc_aviable [%d] -> [%d]........ ", focus, curr_acc_aviable, is_acc_aviable);
            nlohmann::json acc_json;
            acc_json["value"] = (int)is_acc_aviable;
            acc_json["time"] = GetSystemTickMs();
            root_json.merge_patch({{"acc_sta", acc_json}});
        }
        curr_acc_aviable = is_acc_aviable;
    }

    void get_curPath(nlohmann::json &root_json) {
        static uint64_t net_last_send_path_time = NowMs();
        bool is_app_online = ConnectedStatus::app_online() || ConnectedStatus::bt_state();
        uint64_t time_interval_ms = is_app_online ? 2000 : 60 * 60 * 1000;
        // 考虑蓝牙负载情况,无论何种割草模式，统一建图期间不更新curpath
        if(dev_model() != EU_DevModel::MAPPING && NowMs() - net_last_send_path_time > time_interval_ms) {
            std::string str_path_data;
            if (PathUtil::Instance()->GetCurPathData(12, str_path_data)) {
                LOGD("============ Curpath app_online[%d] bt_state[%d] time_interval_ms[%lu]",ConnectedStatus::app_online(),ConnectedStatus::bt_state(),time_interval_ms);
                nlohmann::json curpath_json;
                curpath_json["value"] = str_path_data;
                curpath_json["time"] = GetSystemTickMs();
                root_json.merge_patch({{"curpath", curpath_json}});
                net_last_send_path_time = NowMs();
            } 
        }       
    }

    void get_pose(nlohmann::json &root_json) {
        static auto prev = NowMs();
        auto now = NowMs();
        if (now - prev > 2000) {
            static ModFusionPoseFb prev_pose;
            ModFusionPoseFb cur_pose;
            DevShmObj::dev_mod_shm.GetModByID(MOD_ID_FUSION_POSE_FB, &cur_pose);
            auto diffX = fabs(prev_pose.trans_x - cur_pose.trans_x); // mm
            auto diffY = fabs(prev_pose.trans_y - cur_pose.trans_y); // mm
            // prev_pose.trans_x != cur_pose.trans_x  如果这么判断可能会非常频繁。
            // x y相差 100mm 以上才发送。
            if ((diffX > 100) || (diffY > 100)) {
                // 位置不相等才更新
                nlohmann::json poseJson;
                poseJson["x"] = cur_pose.trans_x;
                poseJson["y"] = cur_pose.trans_y;
                poseJson["yaw"] = cur_pose.yaw;
                root_json.merge_patch({{"pose", poseJson}});
                prev = now; // 每2秒更新一次
                prev_pose = cur_pose;
            }
        }
    }

    void update_battery(nlohmann::json &root_json) {
        ModBatteryFb bat;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
        if (CarrierIo::IsBatteryLevelValid(bat.battery_status) && bat.battery_status != elec) {
            elec = bat.battery_status;
            nlohmann::json json_temp;
            json_temp["value"] = elec;
            json_temp["time"] = GetSystemTickMs();
            root_json.merge_patch({{"elec", json_temp}});
        }
    }

    void get_anti_loss_pose(nlohmann::json &root_json) {
        if (anti_loss_pose_change) {
            nlohmann::json anti_loss_pose_json;
            anti_loss_pose_json["pose_type"] = anti_loss_pose.pose_type;
            if (anti_loss_pose.pose_type == 1) {
                anti_loss_pose_json["pose2d"]["x"] = anti_loss_pose.pose[0];
                anti_loss_pose_json["pose2d"]["y"] = anti_loss_pose.pose[1];
            } else if (anti_loss_pose.pose_type == 2) {
                anti_loss_pose_json["posegps"]["lon"] = anti_loss_pose.pose[0];
                anti_loss_pose_json["posegps"]["lat"] = anti_loss_pose.pose[1];
            }
            root_json.merge_patch({{"anti_loss_pose", anti_loss_pose_json}});
            anti_loss_pose_change.reset();
        }
    }
}