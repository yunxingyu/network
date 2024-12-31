
#include "map_handle.h"
#include "connect_status.h"
#include "date_time.h"
#include "default_config.h"
#include "dev_data_status.h"
#include "event_service.h"
#include "file_param_info.h"
#include "file_utils.h"
#include "ld_log.h"
#include "model_manager.h"
#include "path_util.h"
#include "remote_map_manager.h"
#include "time_uuid.h"
#include "ld_ble_protocol.h"
#include <future>
#include <nlohmann/json.hpp>
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include <bits/types.h>
#include "shm_path.h"

#if IOT_PLATFORM == AWS_IOT
#include "ld_aws_push_data_define.h"
#endif

MapHandle::MapHandle() {
}

MapHandle::~MapHandle() {
}

void MapHandle::OnInit() {
}

void MapHandle::ReplyBuildMapCmd(const std::string &cmd, const std::string &mapping_cmd) {
    Json::Value data;
    data["state"] = mapping_cmd;
    Json::FastWriter writer;
    std::string json_string = writer.write(data);
    uint8_t package_cmd = cmd == "ctl_mapping" ? LdBleByteCmd::LD_BLE_CMD_BUILD_MAPPING : LdBleByteCmd::LD_BLE_CMD_BUILD_FORBID;

    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj) {
        ble_obj->PubData(package_cmd, (char *)json_string.c_str(), json_string.size());
    }
}

int MapHandle::exec_handle(LDCtrlCmd::MappingCtrl &data) {
    if (data.state == MappingStr[REMOTE_BUILD_MAP_INIT]) {
        EventBusService::Instance()->SendEvent(EV_START_REMOTE_CTRL_BUILD_MAP);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_INIT]);
        StopUploadMappingPathThread();
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_PROCESS]) {
        nlohmann::json speed = {{"speed_v", data.speed_v}, {"speed_w", data.speed_w}}; 
        std::string str_state = speed.dump();
        EventBusService::Instance()->SendEvent(EV_REMOTE_CTRL, (char *)str_state.c_str(), str_state.size());
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_CONTINUE]) {
        LOGI("continue control mapping\n");
        EventBusService::Instance()->SendEvent(EV_START_REMOTE_CTRL_BUILD_MAP);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_CONTINUE]);
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_STOP]) {
        EventBusService::Instance()->SendEvent(EV_STOP_REMOTE_CTRL_BUILD_MAP);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_STOP]);
        StopUploadMappingPathThread();
        LOGI("stop control mapping\n");
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_DONE]) {
        EventBusService::Instance()->SendEvent(EV_START_FIND_CHARGE_CMD);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_DONE]);
        StopUploadMappingPathThread();
        LOGI("finish control mapping\n");
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_ACC]) {
        EventBusService::Instance()->SendEvent(EV_APP_START_ACC_MAP);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_ACC]);
        LOGI("app start acc mapping\n");
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_REMOTE_TO_ACC]) {
        EventBusService::Instance()->SendEvent(EV_APP_START_ACC_MAP);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_REMOTE_TO_ACC]);
        LOGI("app switch to acc mapping\n");
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_ACC_TO_REMOTE]) {
        EventBusService::Instance()->SendEvent(EV_START_REMOTE_CTRL_BUILD_MAP);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_ACC_TO_REMOTE]);
        LOGI("app switch to remote mapping\n");
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_PAUSE]) {
        EventBusService::Instance()->SendEvent(EV_PAUSE_BUILD_MAP_CMD);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_PAUSE]);
        LOGI("app pause acc_mapping\n");
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_CONTINUE_ACC]) {
        EventBusService::Instance()->SendEvent(EV_APP_START_ACC_MAP);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_CONTINUE_ACC]);
        LOGI("app continue acc_mapping\n");
        return 1;
    }

    return -1;
}

int MapHandle::exec_handle(LDCtrlCmd::ForbidMappingCtrl& data) {
    if (data.state == BuildMappingStr[REMOTE_BUILD_FORBID_INIT]) {
        EventBusService::Instance()->SendEvent(EV_PREPROCESS_BUILD_FORBID_CMD);
        ReplyBuildMapCmd("ctl_building_forbid", BuildMappingStr[REMOTE_BUILD_FORBID_INIT]);
        LOGI("start forbid mapping\n");
        return 1;

    } else if (data.state == BuildMappingStr[REMOTE_BUILD_FORBID_PROCESS]) {
        nlohmann::json speed = {{"speed_v", data.speed_v}, {"speed_w", data.speed_w}}; 
        std::string str_state = speed.dump();
        EventBusService::Instance()->SendEvent(EV_REMOTE_CTRL, (char *)str_state.c_str(), str_state.size());
        return 1;

    } else if (data.state == BuildMappingStr[REMOTE_BUILD_FORBID_CONTINUE]) {
        EventBusService::Instance()->SendEvent(EV_START_BUILD_FORBID_CMD);
        ReplyBuildMapCmd("ctl_building_forbid", BuildMappingStr[REMOTE_BUILD_FORBID_CONTINUE]);
        LOGI("continue forbid mapping\n");
        return 1;

    } else if (data.state == BuildMappingStr[REMOTE_BUILD_FORBID_STOP]) {
        EventBusService::Instance()->SendEvent(EV_STOP_BUILD_FORBID_CMD);
        ReplyBuildMapCmd("ctl_building_forbid", BuildMappingStr[REMOTE_BUILD_FORBID_STOP]);
        StopUploadMappingPathThread();
        LOGI("stop forbid mapping\n");
        return 1;

    } else if (data.state == BuildMappingStr[REMOTE_BUILD_FORBID_DONE]) {
        EventBusService::Instance()->SendEvent(EV_STOP_BUILD_FORBID_CMD);
        ReplyBuildMapCmd("ctl_building_forbid", BuildMappingStr[REMOTE_BUILD_FORBID_DONE]);
        StopUploadMappingPathThread();
        LOGI("finish forbid mapping\n");
        return 1;
    } else if (data.state == BuildMappingStr[REMOTE_BUILD_FORBID_PREPROCESS]) {
        EventBusService::Instance()->SendEvent(EV_START_BUILD_FORBID_CMD);
        ReplyBuildMapCmd("ctl_building_forbid", BuildMappingStr[REMOTE_BUILD_FORBID_PREPROCESS]);
        LOGI("preprocess forbid mapping\n");
        return 1;

    } else if (data.state == BuildMappingStr[REMOTE_BUILD_FORBID_RESTART]) {
        EventBusService::Instance()->SendEvent(EV_STOP_BUILD_FORBID_CMD);
        EventBusService::Instance()->SendEvent(EV_START_BUILD_FORBID_CMD);
        ReplyBuildMapCmd("ctl_building_forbid", BuildMappingStr[REMOTE_BUILD_FORBID_RESTART]);
        LOGI("restart forbid mapping\n");
        return 1;
    }

    return -1;
}

void MapHandle::SendMapSubComplete(){
    LOGD("SendMapSubComplete +++++ ");
    ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_SUBGRAPH_COMPLETE]);
}

void MapHandle::SendRemoteForbidComplete(){
    LOGD("SendRemoteForbidComplete +++++ ");
    ReplyBuildMapCmd("ctl_building_forbid", BuildMappingStr[REMOTE_BUILD_FORBID_SUBGRAPH_COMPLETE]);
}

int MapHandle::exec_handle(LDCtrlCmd::AreaSetCtrl data) {
    LOGD("MapHandle::AreaSetCtrl=========");

    RemoteMapManager::Instance()->LoadMapAreaToFile(data.forbid_areas, data.custom_areas,
                                                    data.delete_custom_areas, data.delete_forbid_areas, data.delete_remote_forbid_areas);

    FileParamInfo::cur_used_area_id = TimeUUID::generateUUID();

    EventBusService::Instance()->SendEvent(EV_ACTIVE_FORBID_AREA);
    EventBusService::Instance()->SendEvent(EV_SAVE_CONFIG_TO_NVS);
    return 1;
}

int MapHandle::exec_handle(LDCtrlCmd::DeleteMap data) {
    LOGD("MapHandle::DeleteMap========= %d", EV_DELETE_MAP);
    EventBusService::Instance()->SendEvent(EV_DELETE_MAP);
    return 1; // return 0 会提示失败
}

void MapHandle::StartUploadMappingPathThread() {
    LOGD("MapHandle::StartUploadMappingPathThread=========");
    std::lock_guard<std::mutex> lock(map_mutex_);

    MowPath mow_path;
    if (SHM_PATH->GetAllPathPoint(mow_path) == false) {
        last_start_pos_ = 0;
    } else {
        last_start_pos_ = mow_path.path_len;
    }
    
    if (last_start_pos_ >= 1) {
        last_start_pos_ = last_start_pos_ - 1;
    }
    last_send_pos_ = 0;

    if (send_path_thread_status_ == false) {
        send_path_thread_status_ = true;
        std::thread(&MapHandle::UploadMappingPath, this).detach();
    }
}

void MapHandle::StopUploadMappingPathThread() {
    LOGD("MapHandle::StopUploadMappingPathThread=========");
    std::lock_guard<std::mutex> lock(map_mutex_);
    if (send_path_thread_status_ == true) {
        send_path_thread_status_ = false;
    }
}

void MapHandle::SendMappingPathClosed(uint8_t data) {
    LOGD("MapHandle::SendMappingPathClosed=========");
    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj) {
        nlohmann::json root_json = {{"mapping_type", (int)data}};
        std::string str_data = root_json.dump();
        ble_obj->PubData((uint8_t)0x12, str_data.c_str(), str_data.length());
    }
#if IOT_PLATFORM == AWS_IOT
    auto iot_obj = ModelManager::Instance()->IotNetWorkModel();
    if (iot_obj) {
        LdAwsPushData::DataInfo ld_aws_data_info;
        ld_aws_data_info.cmd = LdAwsPushData::EU_CtrlCmd::MAPPING_CLOSED;
        ld_aws_data_info.code = 0;
        ld_aws_data_info.data = {{"mapping_type", (int)data}};

        nlohmann::json root_json = ld_aws_data_info;
        std::string str_data = root_json.dump();

        iot_obj->PushData(str_data.c_str(), str_data.length());
    }
#endif
}

int MapHandle::GetAllPath(LDCtrlCmd::MappingCtrl &data) {
    LOGD("MapHandle::GetAllPath=========");
    is_upload_all_path = true;
    return 0;
}

void MapHandle::UploadMappingPath() {
    LOGD("MapHandle::UploadMappingPath() =========");
    uint64_t last_send_path_time = GetCurrentTickMs();

    static uint32_t cur_total_pos = 0;

    while (send_path_thread_status_) {
        if (is_upload_all_path) {
            uint32_t pos = 0;
            while (send_path_thread_status_) {
                MowPath buff = {};
                uint32_t cur_send_pos = pos;
                if (!PathUtil::Instance()->GetPathData(12, buff, pos, false)) {
                    if (buff.path_len == 0) {
                        is_upload_all_path = false;
                        break;
                    } else {
                        is_upload_all_path = false;
                    }
                }

                // 发送
                if (buff.path_len != 0) {
                    PackBlePath(buff, 0, cur_send_pos);
                }

                if (!is_upload_all_path) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            is_upload_all_path = false;
        }

        uint64_t cur_time = GetCurrentTickMs();
        if (ConnectedStatus::bt_state() == 1 && cur_time - last_send_path_time >= 2000) {
            last_send_path_time = cur_time;

            MowPath buff = {};
            if (PathUtil::Instance()->GetPathData(BLE_SEND_CUR_PATH_POINT_NUM, buff, cur_total_pos, true) == false) {
                SleepMs(200);
                continue;
            }

            uint32_t cur_start_pos = (cur_total_pos <= BLE_SEND_CUR_PATH_POINT_NUM) ? 0 : 
                            ((last_start_pos_ + last_send_pos_ + BLE_SEND_CUR_PATH_POINT_NUM > cur_total_pos) ? (cur_total_pos - BLE_SEND_CUR_PATH_POINT_NUM) :
                            last_start_pos_ + last_send_pos_);
            uint32_t cur_send_pos  = (cur_total_pos <= BLE_SEND_CUR_PATH_POINT_NUM) ? cur_total_pos : BLE_SEND_CUR_PATH_POINT_NUM;
            LOGI("cur_total_pos:%d, last_start_pos:%d, last_send_pos:%d, cur_start_pos:%d, cur_send_pos:%d", cur_total_pos, last_start_pos_, last_send_pos_, cur_start_pos, cur_send_pos);

            PackBlePath(buff, cur_start_pos, cur_send_pos);

            last_start_pos_ = cur_start_pos;  // xcy add.  要更新这两个，否则APP显示的路径很短。
            last_send_pos_  = cur_send_pos; 
        }

        SleepMs(200);
    }

    LOGD("MapHandle::UploadMappingPath() END=========");
}

void MapHandle::PackBlePath(MowPath &mow_path, uint32_t cur_start_pos, uint32_t cur_send_pos) {
    uint32_t headlen            = sizeof(MappingPathDataHead);
    uint32_t datalen            = cur_send_pos * sizeof(Point2D);
    MappingPathDataHead mapping_data_head;
    mapping_data_head.header_len    = headlen;
    mapping_data_head.data_len      = datalen;
    mapping_data_head.total_pos     = cur_send_pos;
    mapping_data_head.start_pos     = cur_start_pos;
    
    std::vector<char> send_buffer;
    send_buffer.clear();
    send_buffer.resize(headlen + datalen);
    memcpy(send_buffer.data(), &mapping_data_head, headlen);
    memcpy(send_buffer.data() + headlen, mow_path.path_points.data(), datalen);

    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj) {
        ble_obj->PubData(LD_BLE_CMD_MAPPING_CUR_PATH, send_buffer.data(), headlen + datalen);
    }
}


// int MapHandle::exec_handle(LDCtrlCmd::MappingCtrl &data) {
//     LDCtrlCmd::MappingCtrlCmd ctrl_cmd = data.ctrl_cmd;
//     switch (ctrl_cmd) {
//     case LDCtrlCmd::MappingCtrlCmd::START:
//         return StartMapping(data);
//         break;
//     case LDCtrlCmd::MappingCtrlCmd::SWITCH:
//         return SwitchMapping(data);
//         break;
//     case LDCtrlCmd::MappingCtrlCmd::STOP:
//         return StopMapping(data);
//         break;
//     case LDCtrlCmd::MappingCtrlCmd::GET_ALL_PATH:
//         return GetAllPath(data);
//         break;
//     }
//     return -1;
// }

// int MapHandle::exec_handle(LDCtrlCmd::AreaSetCtrl data) {
//     LOGD("MapHandle::AreaSetCtrl=========");

//     RemoteMapManager::Instance()->LoadMapAreaToFile(data.forbid_areas, data.custom_areas,
//                                                     data.delete_custom_areas, data.delete_forbid_areas, data.delete_remote_forbid_areas);

//     FileParamInfo::cur_used_area_id = TimeUUID::generateUUID();

//     EventBusService::Instance()->SendEvent(EV_ACTIVE_FORBID_AREA);
//     EventBusService::Instance()->SendEvent(EV_SAVE_CONFIG_TO_NVS);
//     return 0;
// }

// int MapHandle::exec_handle(LDCtrlCmd::DeleteMap data) {
//     LOGD("MapHandle::DeleteMap========= %d", EV_DELETE_MAP);
//     EventBusService::Instance()->SendEvent(EV_DELETE_MAP);
//     return 0;
// }

// void MapHandle::StartUploadMappingPathThread() {
//     LOGD("MapHandle::StartUploadMappingPathThread=========");
//     std::lock_guard<std::mutex> lock(map_mutex_);
//     if (is_thread_finish) {
//         stop_thread = false;
//         is_thread_finish = false;
//         std::thread(&MapHandle::UploadMappingPath, this).detach();
//     }
// }

// void MapHandle::StopUploadMappingPathThread() {
//     LOGD("MapHandle::StopUploadMappingPathThread=========");
//     std::lock_guard<std::mutex> lock(map_mutex_);
//     stop_thread = true;
// }

// void MapHandle::SendMappingPathClosed(uint8_t data) {
//     LOGD("MapHandle::SendMappingPathClosed=========");
//     auto ble_obj = ModelManager::Instance()->BleModel();
//     if (ble_obj) {
//         nlohmann::json root_json = {{"mapping_type", (int)data}};
//         std::string str_data = root_json.dump();
//         ble_obj->PubData((uint8_t)0x12, str_data.c_str(), str_data.length());
//     }
// #if IOT_PLATFORM == AWS_IOT
//     auto iot_obj = ModelManager::Instance()->IotNetWorkModel();
//     if (iot_obj) {
//         LdAwsPushData::DataInfo ld_aws_data_info;
//         ld_aws_data_info.cmd = LdAwsPushData::EU_CtrlCmd::MAPPING_CLOSED;
//         ld_aws_data_info.code = 0;
//         ld_aws_data_info.data = {{"mapping_type", (int)data}};

//         nlohmann::json root_json = ld_aws_data_info;
//         std::string str_data = root_json.dump();

//         iot_obj->PushData(str_data.c_str(), str_data.length());
//     }
// #endif
// }

// int MapHandle::StartMapping(LDCtrlCmd::MappingCtrl &data) {
//     LOGD("MapHandle::StartMapping=========");
//     if (data.mapping_type == LDCtrlCmd::MappingType::ACC) {
//         LOGD("MapHandle::StartMapping=======ACC==");
//         EventBusService::Instance()->SendEvent(EV_APP_START_ACC_MAP);
//     } else if (data.mapping_type == LDCtrlCmd::MappingType::REMOTE) {
//         LOGD("MapHandle::StartMapping=======REMOTE==");
//         EventBusService::Instance()->SendEvent(EV_START_REMOTE_CTRL_BUILD_MAP);
//     } else if (data.mapping_type == LDCtrlCmd::MappingType::REMOTE_AREA) {
//         LOGD("MapHandle::StartMapping=======REMOTE_AREA==");
//         EventBusService::Instance()->SendEvent(EV_START_BUILD_FORBID_CMD);
//     } else {
//         LOGE("unknown mapping type");
//         return -1;
//     }

//     // StartUploadMappingPathThread();
//     return 0;
// }

// int MapHandle::StopMapping(LDCtrlCmd::MappingCtrl &data) {
//     LOGD("MapHandle::StopMapping=========");
//     EventBusService::Instance()->SendEvent(EV_STOP_REMOTE_CTRL_BUILD_MAP);
//     if (data.stop_type == LDCtrlCmd::MappingStopType::STOP_AND_CHARGE) {
//         EventBusService::Instance()->SendEvent(EV_START_FIND_CHARGE_CMD);
//     }
//     StopUploadMappingPathThread();
//     return 0;
// }

// int MapHandle::SwitchMapping(LDCtrlCmd::MappingCtrl &data) {
//     LOGD("MapHandle::SwitchMapping=========");
//     // 暂不支持
//     LOGE("switch mapping");
//     return 0;
// }

// int MapHandle::GetAllPath(LDCtrlCmd::MappingCtrl &data) {
//     LOGD("MapHandle::GetAllPath=========");
//     is_upload_all_path = true;
//     return 0;
// }

// void MapHandle::UploadMappingPath() {
//     LOGD("MapHandle::UploadMappingPath() =========");
//     uint64_t last_send_path_time = GetCurrentTickMs();

//     static uint32_t cur_real_path_pos = 0;

//     while (!stop_thread) {
//         if (is_upload_all_path) {
//             uint32_t pos = 0;
//             while (!stop_thread) {
//                 MowPath buff = {};
//                 uint32_t cur_send_pos = pos;
//                 if (!PathUtil::Instance()->GetPathData(12, buff, pos, false)) {
//                     if (buff.path_len == 0) {
//                         is_upload_all_path = false;
//                         break;
//                     } else {
//                         is_upload_all_path = false;
//                     }
//                 }

//                 // 发送
//                 if (buff.path_len != 0) {
//                     PackBlePath(buff, cur_send_pos);
//                 }

//                 if (!is_upload_all_path) {
//                     break;
//                 }
//                 std::this_thread::sleep_for(std::chrono::milliseconds(100));
//             }
//             is_upload_all_path = false;
//         }

//         uint64_t cur_time = GetCurrentTickMs();
//         if (ConnectedStatus::bt_state() == 1 && cur_time - last_send_path_time >= 2000) {
//             last_send_path_time = cur_time;

//             MowPath buff = {};
//             if (!PathUtil::Instance()->GetPathData(12, buff, cur_real_path_pos, true)) {
//                 std::this_thread::sleep_for(std::chrono::milliseconds(200));
//                 continue;
//             }

//             int buff_size = buff.path_points.size();
//             LOGD("MapHandle::UploadMappingPath() cur_real_path_pos=%d, buff_size=%d", cur_real_path_pos, buff_size);

//             // 发送
//             uint32_t cur_send_pos = cur_real_path_pos - 12;
//             if (buff_size < 12) {
//                 cur_send_pos = cur_real_path_pos - buff_size;
//             }

//             PackBlePath(buff, cur_send_pos);
//         }

//         std::this_thread::sleep_for(std::chrono::milliseconds(200));
//     }

//     LOGD("MapHandle::UploadMappingPath() END=========");
//     is_thread_finish = true;
// }

// void MapHandle::PackBlePath(MowPath &buff, uint32_t start_pos) {
//     std::vector<char> send_buffer;
//     int buff_size = buff.path_points.size();
//     int send_buffer_len = buff_size * sizeof(Point2D) + 4;

//     send_buffer.resize(send_buffer_len);
//     memcpy(send_buffer.data(), &start_pos, 4);
//     memcpy(send_buffer.data() + 4, (const char *)buff.path_points.data(), buff_size * sizeof(Point2D));
//     auto ble_obj = ModelManager::Instance()->BleModel();
//     if (ble_obj) {
//         ble_obj->PubData((uint8_t)0x08, send_buffer.data(), send_buffer_len);
//     }
// }
