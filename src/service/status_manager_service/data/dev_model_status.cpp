#include "dev_model_status.h"
#include "base64_encode.h"
#include "data_common.h"
#include "data_protocol.h"
#include "dev_shm.h"

namespace DevModelStatus {
    ParamMonitor<EU_DevModel> dev_model{EU_DevModel::IDLE};
    ParamMonitor<std::string> curpath{""};
    ParamMonitor<EU_MappingStatus> mapping_status{EU_MappingStatus::MAX_CNT};
    OtaStatus ota_status{EU_OtaState::WAIT_DOWNLOAD, 0};
    ParamMonitor<MowingStatus> mowing_status{{0, 0}};
    int mow_zone; // 割草划区任务状态
    int mow_full; // 割草全图任务状态

    ParamMonitor<bool> ota_status_changed{false};
    int ota_upgrade_type{0};

    bool need_send_cur_path{false};
    int32_t last_send_path_time = GetCurrentTickMs();

    void get_upgrading_status(nlohmann::json &root_json); // TODO: 获取固件升级进度
    void get_mowing_info();                               // TODO: 获取割草机信息
    void get_curPath(nlohmann::json &root_json);          // 更新当前路径
    void get_mow_zone_status(nlohmann::json &root_json);  // 更新割草划区任务状态
    void get_mow_full_status(nlohmann::json &root_json);  // 更新割草划区任务状态

    void change_ota_status() {
        if (ota_status_changed) {
            ota_status_changed = false;
        } else {
            ota_status_changed = true;
        }
    }

    void on_init() {
        // 获取设备状态
        ModUIBoardStatusFb mow_status;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_UI_BOARD_STATUS_FB, &mow_status);
        dev_model.reset((DevModelStatus::EU_DevModel)mow_status.MowerStatus);
    }

    void get_all_status(nlohmann::json &root_json) {
        nlohmann::json robot_sta; // devlop分支协议
        robot_sta["value"] = dev_model();
        robot_sta["time"] = GetSystemTickSec();
        root_json.merge_patch({{"robot_sta", robot_sta}});
        get_upgrading_status(root_json);

        if (1) 
        {
            if (EU_MappingStatus::ACC_MAPPING == mapping_status()) // devlop分支协议
            {
                int32_t sec = GetSystemTickSec();
                nlohmann::json acc_json;
                acc_json["value"] = 1;
                acc_json["time"] = sec;
                root_json.merge_patch({{"acc_sta", acc_json}});
            }
            else
            {
                int32_t sec = GetSystemTickSec();
                nlohmann::json acc_json;
                acc_json["value"] = 0;
                acc_json["time"] = sec;
                root_json.merge_patch({{"acc_sta", acc_json}});
            }

            nlohmann::json map_sta; // devlop分支协议
            map_sta["value"] = mapping_status();
            map_sta["time"] = GetSystemTickSec();
            root_json.merge_patch({{"map_sta", map_sta}});
        }
#if 0
        if (dev_model() == EU_DevModel::ZONE_MOWING ||
            dev_model() == EU_DevModel::GLOBAL_MOWING ||
            dev_model() == EU_DevModel::POINT_MOWING) {
#endif 
        if(1){  // 直接获取。机器重启后，要清空割草信息。
            get_mowing_info(); // TODO: 获取割草机信息
            int32_t sec = GetSystemTickSec();
            nlohmann::json mowing_time_new_josn;
            mowing_time_new_josn["value"] = mowing_status().mowing_time;
            mowing_time_new_josn["time"] = sec;
            nlohmann::json mowing_area_new_json;
            mowing_area_new_json["value"] = mowing_status().mowing_area;
            mowing_area_new_json["time"] = sec;

            root_json.merge_patch({{"mowing_time_new", mowing_time_new_josn}});
            root_json.merge_patch({{"mowing_area_new", mowing_area_new_json}});
        }

        ModMowStatusFb zone_mow_st;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_ZONE_MOW_STATUS_FB, &zone_mow_st);
        mow_zone = (int)zone_mow_st.mow_status;
        root_json.merge_patch({{"mow_zone", mow_zone}});

        ModMowStatusFb full_mow_st;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_GLOBAL_MOW_STATUS_FB, &full_mow_st);
        mow_full = (int)full_mow_st.mow_status;
        root_json.merge_patch({{"mow_full", mow_full}});
    }

    void get_changed_status(nlohmann::json &root_json) {
        bool bSendModel = false;
        if (dev_model) {
            dev_model.reset();
            nlohmann::json robot_sta; // devlop分支协议
            robot_sta["value"] = dev_model();
            robot_sta["time"] = GetSystemTickSec();
            root_json.merge_patch({{"robot_sta", robot_sta}});
            bSendModel = true;
        }
        get_upgrading_status(root_json);

        if (mapping_status || bSendModel) {
            mapping_status.reset();
            if (EU_MappingStatus::ACC_MAPPING == mapping_status()) // devlop分支协议
            {
                int32_t sec = GetSystemTickSec();
                nlohmann::json acc_json;
                acc_json["value"] = 1;
                acc_json["time"] = sec;
                root_json.merge_patch({{"acc_sta", acc_json}});
            }
            else
            {
                int32_t sec = GetSystemTickSec();
                nlohmann::json acc_json;
                acc_json["value"] = 0;
                acc_json["time"] = sec;
                root_json.merge_patch({{"acc_sta", acc_json}});
            }

            nlohmann::json map_sta; // devlop分支协议
            map_sta["value"] = mapping_status();
            map_sta["time"] = GetSystemTickSec();
            root_json.merge_patch({{"map_sta", map_sta}});
        }

        if (dev_model() == EU_DevModel::ZONE_MOWING ||
            dev_model() == EU_DevModel::GLOBAL_MOWING ||
            dev_model() == EU_DevModel::POINT_MOWING) {

            get_mowing_info(); // TODO: 获取割草机信息
            if (mowing_status) {
                int32_t sec = GetSystemTickSec();
                nlohmann::json mowing_time_new_josn;
                mowing_time_new_josn["value"] = mowing_status().mowing_time;
                mowing_time_new_josn["time"] = sec;
                nlohmann::json mowing_area_new_json;
                mowing_area_new_json["value"] = mowing_status().mowing_area;
                mowing_area_new_json["time"] = sec;

                root_json.merge_patch({{"mowing_time_new", mowing_time_new_josn}});
                root_json.merge_patch({{"mowing_area_new", mowing_area_new_json}});
            }
        }

        get_curPath(root_json);
        get_mow_zone_status(root_json);
        get_mow_full_status(root_json);
        get_pose(root_json);
    }

    void get_upgrading_status(nlohmann::json &root_json) {
        // 静默升级不上保状态
        if (ota_upgrade_type == 1) {
            return;
        }
        if (dev_model() == EU_DevModel::OTA) {
            static int progress = 0;
            if (ota_status.ota_state == EU_OtaState::DOWNLOADING) {
                if (progress != ota_status.ota_progress) {
                    root_json.merge_patch({{"ota_status", ota_status}});
                    progress = ota_status.ota_progress;
                    if (progress == 100) {
                        ota_status.ota_state = EU_OtaState::UPGRADING;
                    }
                }
            } else if (ota_status.ota_state == EU_OtaState::UPGRADING) {
                ModOtaProgressFb ota_upgrade_progress;
                DevShmObj::dev_mod_shm.GetModByID(MOD_ID_OTA_PROGRESS_FB, &ota_upgrade_progress);
                ota_status.ota_progress = (int)((ota_upgrade_progress.total_progress - 80) / 0.2);
                root_json.merge_patch({{"ota_status", ota_status}});
            } else if (ota_status.ota_state == EU_OtaState::MD5_ERROR ||
                       ota_status.ota_state == EU_OtaState::FAILED ||
                       ota_status.ota_state == EU_OtaState::SUCCESS) {
                root_json.merge_patch({{"ota_status", ota_status}});
            }
        } else if (ota_status_changed) {
            root_json.merge_patch({{"ota_status", ota_status}});
            ota_status_changed.reset();
        }
    }

    void get_mowing_info() {
        MowingStatus mowing_info;
        ModMowRecordFb mow_record_fb;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_MOW_RECORD, &mow_record_fb);

        mowing_info.mowing_time = mow_record_fb.mow_time;
        mowing_info.mowing_area = mow_record_fb.mow_area;

        mowing_status = mowing_info;
    }

    void clean_mowing_status()
    {
        LOGI("clean_mowing_status() .......... ");
        MowingStatus mowing_info;
        mowing_info.mowing_time = 0;
        mowing_info.mowing_area = 0;
        mowing_status = mowing_info;
    }

    void get_curPath(nlohmann::json &root_json) {
        static uint32_t pos = 0;
        if (need_send_cur_path ||
            dev_model() == EU_DevModel::GLOBAL_MOWING ||
            dev_model() == EU_DevModel::ZONE_MOWING ||
            dev_model() == EU_DevModel::POINT_MOWING ||
            dev_model() == EU_DevModel::BACK_TO_DOCK ||
            dev_model() == EU_DevModel::RESUME_POINT) {
            if (GetCurrentTickMs() - last_send_path_time < 2000) {
                return;
            }
            
            need_send_cur_path = false;
            MowPath buff = {};
            if (!PathUtil::Instance()->GetPathData(12, buff, pos, true)) {
                return;
            }
            int buff_size = buff.path_points.size();
            if (buff_size <= 0) {
                return;
            }
            uint32_t cur_send_pos = pos - 12;
            if (buff_size < 12) {
                cur_send_pos = pos - buff_size;
            }

            std::string str_path_data;
            PathUtil::Instance()->ParsePathData(buff, cur_send_pos, str_path_data);
            root_json.merge_patch({{"curpath", str_path_data}});
            last_send_path_time = GetCurrentTickMs();
        }

        if (dev_model() == EU_DevModel::MAPPING) {
            MowPath buff = {};
            if (!PathUtil::Instance()->GetPathData(12, buff, pos, true)) {
                return;
            }
            if (GetCurrentTickMs() - last_send_path_time < 2000) {
                return;
            }

            int buff_size = buff.path_points.size();
            if (buff.path_points.size() <= 0) {
                return;
            }

            uint32_t cur_send_pos = pos - 12;
            if (buff_size < 12) {
                cur_send_pos = pos - buff_size;
            }

            int send_buffer_len = buff_size * sizeof(Point2D) + 4;
            std::vector<char> send_buffer;
            send_buffer.resize(send_buffer_len);
            memcpy(send_buffer.data(), &cur_send_pos, 4);
            memcpy(send_buffer.data() + 4, (const char *)buff.path_points.data(), buff_size * sizeof(Point2D));

            LOGD("mapping. cur_send_pos:%d pos:%d", cur_send_pos, pos);
            std::vector<char> base64_buffer;
            base64_buffer.resize(send_buffer_len * 2);
            base64_encode((const uint8_t *)send_buffer.data(), send_buffer_len, base64_buffer.data());
            root_json.merge_patch({{"curpath", base64_buffer.data()}}); // xcy add. devlop协议没有mapping_path
            last_send_path_time = GetCurrentTickMs();
        }
    }

    void get_mow_zone_status(nlohmann::json &root_json) {
        ModMowStatusFb zone_mow_st;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_ZONE_MOW_STATUS_FB, &zone_mow_st);
        int cur_mow_zone = (int)zone_mow_st.mow_status;
        if (mow_zone != cur_mow_zone) {
            mow_zone = cur_mow_zone;
            root_json.merge_patch({{"mow_zone", mow_zone}});
        }
    }

    void get_mow_full_status(nlohmann::json &root_json) {
        ModMowStatusFb full_mow_st;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_GLOBAL_MOW_STATUS_FB, &full_mow_st);

        int cur_mow_full = (int)full_mow_st.mow_status;
        if (mow_full != cur_mow_full) {
            mow_full = cur_mow_full;
            root_json.merge_patch({{"mow_full", mow_full}});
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
}