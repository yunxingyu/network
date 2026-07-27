
#include "map_handle.h"
#include "connect_status.h"
#include "date_time.h"
#include "default_config.h"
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
#include "dev_model_status.h"
#include "platform_type.h"
#include "map_status.h"
#include "plan_manager.h"
#include "multiple_map_manager.h"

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
    uint8_t package_cmd = 0;
    if (cmd == "ctl_mapping") {
        package_cmd = LdBleByteCmd::LD_BLE_CMD_BUILD_MAPPING;
    } else if (cmd == "ctl_building_forbid") {
        package_cmd = LdBleByteCmd::LD_BLE_CMD_BUILD_FORBID;
    } else if (cmd == "ctl_building_dump") {
        package_cmd = LdBleByteCmd::LD_BLE_CMD_BUILD_DUMP;
    } else if (cmd == "ctl_building_bridge") {
        package_cmd = LdBleByteCmd::LD_BLE_CMD_ECEL_BRIGE;
    } else if (cmd == "ctl_building_border") {
        package_cmd = LdBleByteCmd::LD_BLE_CMD_BUILD_BORDER;
    }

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
        MapStatus::MappingTask task = MapStatus::current_mapping_task();
        if (task.mapping_sub_state == MOWER_SUB_STATUS::MS_SUB_NULL) {
            LOGD("recv continue mapping. map_sta is idle. start remote ctrl build map");
            EventBusService::Instance()->SendEvent(EV_START_REMOTE_CTRL_BUILD_MAP);
        } else {
            LOGD("recv continue mapping. send continue event. ");
            EventBusService::Instance()->SendEvent(EV_CONTINUE_RECORD_REMOTE_CONTROL_PATH);
        }
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_CONTINUE]);

        task.mapping_map_pending = 0;
        MapStatus::current_mapping_task = task;
        LOGD("**********exec_handle task:%d,pending:%d,task_id:%llu", task.mapping_type, task.mapping_map_pending, task.mapping_task_id);
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_STOP]) {
        EventBusService::Instance()->SendEvent(EV_STOP_REMOTE_CTRL_BUILD_MAP);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_STOP]);
        StopUploadMappingPathThread();
        LOGI("stop control mapping\n");
        return 1;

    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_DONE]) {
        EventBusService::Instance()->SendEvent(EV_FINISH_RECORD_REMOTE_CONTROL_PATH);
        ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_DONE]);
        StopUploadMappingPathThread();
        LOGI("finish control mapping\n");

        MapStatus::MappingTask task = MapStatus::current_mapping_task();
        task.mapping_map_pending = 0;
        MapStatus::current_mapping_task = task;
        LOGD("**********exec_handle task:%d,pending:%d,task_id:%llu", task.mapping_type, task.mapping_map_pending, task.mapping_task_id);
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
    } else if (data.state == MappingStr[REMOTE_BUILD_MAP_REQ_CLOSE_STATUS]) {
        LOGI("app continue acc_mapping mapping_is_close_:%d\n", mapping_is_close_.load());
        if(mapping_is_close_) // 闭合状态时直接回复完成状态，让APP可以弹窗
            ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_SUBGRAPH_COMPLETE]);
        else
            ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_REQ_CLOSE_STATUS]);        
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
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        EventBusService::Instance()->SendEvent(EV_START_BUILD_FORBID_CMD);
        ReplyBuildMapCmd("ctl_building_forbid", BuildMappingStr[REMOTE_BUILD_FORBID_RESTART]);
        StopUploadMappingPathThread();
        LOGI("restart forbid mapping\n");
        return 1;
    }

    return -1;
}

void MapHandle::SendMapSubComplete(){
    LOGD("SendMapSubComplete +++++ ");
    ReplyBuildMapCmd("ctl_mapping", MappingStr[REMOTE_BUILD_MAP_SUBGRAPH_COMPLETE]);
}

void MapHandle::SetMappingCloseStatus(bool status)
{
    LOGD("SetMappingCloseStatus +++++ status:%d ", status);
    mapping_is_close_ = status;
}

void MapHandle::SendRemoteForbidComplete(){
    LOGD("SendRemoteForbidComplete +++++ ");
    ReplyBuildMapCmd("ctl_building_forbid", BuildMappingStr[REMOTE_BUILD_FORBID_SUBGRAPH_COMPLETE]);
}

int MapHandle::exec_handle(LDCtrlCmd::AreaSetCtrl data) {
    LOGD("MapHandle::AreaSetCtrl=========");

    RemoteMapManager::Instance()->LoadMapAreaToFile(
        data.forbid_areas, 
        data.custom_areas,
        data.dump_grass_areas,
        data.delete_custom_areas,
        data.delete_forbid_areas,
        data.delete_remote_forbid_areas,
        data.delete_dump_areas,
        data.region_areas,
        data.ridable_areas,
        data.delete_ridable_areas,
        data.edge_cutting_areas,
        data.delete_edge_cutting_areas,
        data.restore_custom_areas,
        data.restore_region_areas,
        data.restore_ridable_areas);

    if (RemoteMapManager::Instance()->BuildIotMapTarGz() == true) {
        MapAreaJson::MapAreaInfo map_area_info;
        RemoteMapManager::Instance()->GetMapAreaInfo(map_area_info);
        FileParamInfo::cur_used_area_id = map_area_info.area_id; // 避免上报的area_id与文件里的不一致；
        LOGD("FileParamInfo::cur_used_area_id = %s",FileParamInfo::cur_used_area_id().c_str());
        FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
        EventBusService::Instance()->SendEvent(EV_SAVE_CONFIG_TO_NVS);
        return 1;
    } else {
        LOGE("MapHandle::AreaSetCtrl build iot map tar gz failed");
        return -1;
    }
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
        LOGD("MapHandle::StartUploadMappingPathThread SHM_PATH->GetAllPathPoint[false] last_start_pos_ = %d",last_start_pos_);
    } else {
        last_start_pos_ = mow_path.path_len;
        is_update_last_start_pos_ = true;
        LOGD("MapHandle::StartUploadMappingPathThread last_start_pos_ = %d",last_start_pos_);
    }
    
    if (last_start_pos_ >= 1) {
        last_start_pos_ = last_start_pos_ - 1;
    }
    cur_start_pos_ = last_start_pos_;
    last_send_pos_ = 0;
    // TODO:开始新任务要将前一次的标志位清零，否则会触发(pos_limit >= pos)的逻辑，导致路径无法正常更新，直至生成超过12个路径点才恢复正常
    req_all_mapping_path_start_pos_ = 0;
    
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
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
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
    }
}

int MapHandle::GetAllPath(LDCtrlCmd::MappingCtrl &data) {
    LOGD("MapHandle::GetAllPath=========");
    is_upload_all_path_ = true;
    return 0;
}

int MapHandle::exec_handle(LDCtrlCmd::ReqAllMappingPath& data)
{
    req_all_mapping_path_start_pos_ = data.start_pos; // 和APP确认，这里的start_pos是上一次发送位置的增量；
    is_upload_all_path_ = true;
    LOGD("MapHandle::ReqAllMappingPath ========= last_start_pos_[%d] data.start_pos[%d]",last_start_pos_,data.start_pos);
    return 1;
}

int MapHandle::exec_handle(LDCtrlCmd::CleanMode& data)
{
    LOGD("MapHandle::CleanMode =========");
    EventBusService::Instance()->SendEvent(EV_CLEAN_MODE_CMD);
    return 1;
}

// 1、已删除冗余逻辑与变量；2、条件判断逻辑作了优化；
void MapHandle::UploadMappingPath() {
    LOGD("MapHandle::UploadMappingPath() =========");
    uint64_t last_send_path_time = GetCurrentTickMs();
    uint32_t cur_total_pos = 0;
    while (send_path_thread_status_) {
        if (is_upload_all_path_) {
            uint32_t last_cur_send_pos = cur_start_pos_ + req_all_mapping_path_start_pos_,last_cur_send_len = 0,pos_limit = cur_start_pos_ + req_all_mapping_path_start_pos_,pos = pos_limit;
            LOGD("MapHandle::UploadMappingPath() cur_start_pos_[%d] last_cur_send_pos[%d]",cur_start_pos_,last_cur_send_pos);            
            while (send_path_thread_status_) {
                MowPath buff = {};
                if (!PathUtil::Instance()->GetPathData(BLE_SEND_CUR_PATH_POINT_NUM, buff, pos, false)) {
                    is_upload_all_path_ = false;
                    if (buff.path_len == 0) {
                        LOGW("MapHandle::UploadMappingPath() buff.path_len = 0!!!");
                        break;
                    }
                }

                if (pos_limit >= pos) // 等待路径更新
                {
                    LOGD("MapHandle::UploadMappingPath() pos_limit[%d] >= pos[%d]",pos_limit,pos);
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    continue;
                }
                uint32_t cur_send_pos = last_cur_send_pos + last_cur_send_len < pos ? last_cur_send_pos + last_cur_send_len : pos;
                uint32_t cur_send_len = pos - cur_send_pos > BLE_SEND_CUR_PATH_POINT_NUM ? BLE_SEND_CUR_PATH_POINT_NUM : pos - cur_send_pos;
                LOGD("MapHandle::UploadMappingPath() send all path. cur_send_pos:%d pos:%d path_len:%d,cur_send_len:%d",
                    cur_send_pos, pos, buff.path_len,cur_send_len);

                // 发送
                if (cur_send_len != 0) {
                    PackBlePath(buff, cur_send_pos, cur_send_len);
                }

                last_cur_send_pos = cur_send_pos;
                last_cur_send_len = cur_send_len;

                if (!is_upload_all_path_) { // 优化路径上报逻辑，修复在路径未变化时未上报全路径的问题，优化条件判断逻辑
                    LOGE("MapHandle::UploadMappingPath() !is_upload_all_path_");
                    break;
                }

                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            is_upload_all_path_ = false;
        }

        uint64_t cur_time = GetCurrentTickMs();
        if (ConnectedStatus::bt_state() == 1 && cur_time - last_send_path_time >= 2000) {
            last_send_path_time = cur_time;

            MowPath buff = {};
            // cur_total_pos 初始化为局部变量不会导致状态丢失，因为它会在下面的接口函数中被赋值，不会在多线程中使用，不会导致数据竞争；
            if (PathUtil::Instance()->GetPathData(BLE_SEND_CUR_PATH_POINT_NUM, buff, cur_total_pos, true) == false) { 
                LOGW("PathUtil::Instance()->GetPathData failed!!!");
                SleepMs(200);
                continue;
            }

            if (cur_total_pos == cur_total_pos_last_ && buff.path_id == path_id_last_) { // 避免重复上报相同的路径；
                LOGW("cur_total_pos dont change!!!cur_total_pos[%u] path_id[%lu]",cur_total_pos,buff.path_id);
                SleepMs(200);
                continue;
            }
            path_id_last_ = buff.path_id;
            cur_total_pos_last_ = cur_total_pos;

            if (is_update_last_start_pos_ && (last_start_pos_ >= cur_total_pos)){ 
                LOGD("is_update_last_start_pos_ last_start_pos_[%d] cur_total_pos[%d]",last_start_pos_,cur_total_pos);
                continue;      
            }
            is_update_last_start_pos_ = false;

            if (last_start_pos_ + last_send_pos_ >= cur_total_pos) {
                LOGD("[last_start_pos_ + last_send_pos_ > cur_total_pos] last_start_pos_ = %d last_send_pos_ = %d cur_total_pos = %d",last_start_pos_,last_send_pos_,cur_total_pos);
                continue;
            }

            uint32_t cur_start_pos = 0,cur_send_pos = 0;
            if (cur_total_pos - last_start_pos_ < BLE_SEND_CUR_PATH_POINT_NUM){
                cur_start_pos = last_start_pos_ + last_send_pos_ < cur_total_pos ? last_start_pos_ + last_send_pos_ : cur_total_pos;
                cur_send_pos  = cur_total_pos - cur_start_pos > 0 ? cur_total_pos - cur_start_pos : 0;
            }else{
                // cur_start_pos = (cur_total_pos <= BLE_SEND_CUR_PATH_POINT_NUM) ? 0 : 
                //                 ((last_start_pos_ + last_send_pos_ + BLE_SEND_CUR_PATH_POINT_NUM > cur_total_pos) ? (cur_total_pos - BLE_SEND_CUR_PATH_POINT_NUM) :
                //                 last_start_pos_ + last_send_pos_);
                cur_start_pos = (cur_total_pos <= BLE_SEND_CUR_PATH_POINT_NUM) ? 0 : (cur_total_pos - BLE_SEND_CUR_PATH_POINT_NUM);
                cur_send_pos  = (cur_total_pos <= BLE_SEND_CUR_PATH_POINT_NUM) ? cur_total_pos : BLE_SEND_CUR_PATH_POINT_NUM;
            }
            
            LOGI("cur_total_pos:%d, last_start_pos:%d, last_send_pos:%d, cur_start_pos:%d, cur_send_pos:%d", cur_total_pos, last_start_pos_, last_send_pos_, cur_start_pos, cur_send_pos);
            
            PathUtil::Instance()->LogCoordinate(buff,std::string("UploadMappingPath"));

            PackBlePath(buff, cur_start_pos, cur_send_pos);

            last_start_pos_ = cur_start_pos;  // xcy add.  要更新这两个，否则APP显示的路径很短。
            last_send_pos_  = cur_send_pos; 
        } else {
            if (cur_time - last_send_path_time >= 2000) {
                LOGW("MapHandle::UploadMappingPath bt_state[%d]",ConnectedStatus::bt_state());
            }
        }
        SleepMs(200);
    }

    LOGD("MapHandle::UploadMappingPath() END=========");
}

void MapHandle::PackBlePath(MowPath &mow_path, uint32_t cur_start_pos, uint32_t cur_send_pos) {
    uint32_t headlen            = sizeof(MappingPathDataHead);
    uint32_t datalen            = cur_send_pos * sizeof(Point2DForShow);
    MappingPathDataHead mapping_data_head;
    mapping_data_head.header_len    = headlen;
    mapping_data_head.data_len      = datalen;
    mapping_data_head.total_pos     = cur_send_pos;
    mapping_data_head.start_pos     = cur_start_pos;
    mapping_data_head.version       = MAPPING_PATH_DATA_HEAD_VERSION;
    
    std::vector<char> send_buffer;
    send_buffer.clear();
    send_buffer.resize(headlen + datalen);
    memcpy(send_buffer.data(), &mapping_data_head, headlen);
    memcpy(send_buffer.data() + headlen, mow_path.path_points.data() + (mow_path.path_len - cur_send_pos), datalen);

    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj) {
        ble_obj->PubData(LD_BLE_CMD_MAPPING_CUR_PATH, send_buffer.data(), headlen + datalen);
    }
}

int MapHandle::exec_handle(LDCtrlCmd::DumpMappingCtrl data) {
    LOGD("MapHandle::DumpMappingCtrl=========");
    if (data.state == BuildDumpStr[REMOTE_BUILD_DUMP_INIT]) {
        StopUploadMappingPathThread();
        EventBusService::Instance()->SendEvent(EV_BUILD_OUT_DUMP_ZONE_CMD);
        ReplyBuildMapCmd("ctl_building_dump", BuildDumpStr[REMOTE_BUILD_DUMP_INIT]);
        LOGI("start dump mapping\n");
        return 1;
    } else if (data.state == BuildDumpStr[REMOTE_BUILD_DUMP_PROCESS]) {
        nlohmann::json speed = {{"speed_v", data.speed_v}, {"speed_w", data.speed_w}}; 
        std::string str_state = speed.dump();
        EventBusService::Instance()->SendEvent(EV_REMOTE_CTRL, (char *)str_state.c_str(), str_state.size());
        return 1;
    } else if (data.state == BuildDumpStr[REMOTE_BUILD_DUMP_SET]) {
        ReplyBuildMapCmd("ctl_building_dump", BuildDumpStr[REMOTE_BUILD_DUMP_SET]);
        LOGI("set dump mapping\n");

        CheckDumpArea(data);
        return 1;
    } else if (data.state == BuildDumpStr[REMOTE_BUILD_DUMP_CONTINUE]) {
        EventBusService::Instance()->SendEvent(EV_APP_BUILD_DUMP_CONTINUE);
        ReplyBuildMapCmd("ctl_building_dump", BuildDumpStr[REMOTE_BUILD_DUMP_CONTINUE]);

        MapStatus::MappingTask task = MapStatus::current_mapping_task();
        task.mapping_dump_pending = 0;
        MapStatus::current_mapping_task = task;
        LOGI("continue dump mapping\n");
        return 1;
    } else if (data.state == BuildDumpStr[REMOTE_BUILD_DUMP_FINSH]) {
        EventBusService::Instance()->SendEvent(EV_STOP_BUILD_DUMP_ZONE_CMD);
        ReplyBuildMapCmd("ctl_building_dump", BuildDumpStr[REMOTE_BUILD_DUMP_FINSH]);
        StopUploadMappingPathThread();
        LOGI("finsh dump mapping\n");
        return 1;
    }

    return -1;
}

void MapHandle::CheckDumpArea(const LDCtrlCmd::DumpMappingCtrl& data) {
    LDCtrlCmd::AreaSetCtrl area_set_ctrl;
    area_set_ctrl.dump_grass_areas = data.dump_grass_areas;
    
    // 转换为 JSON 对象
    nlohmann::json area_set_json = area_set_ctrl;
    std::string region_json = area_set_json.dump();
    EventBusService::Instance()->SendEvent(EV_APP_SET_CREATE_DUMP_REGION_END, (char *)region_json.c_str(), region_json.size());
    LOGI("CheckDumpArea +++++ region_json:%s", region_json.c_str());

    int32_t recv_len = 0;
    uint8_t event_buffer[1024];
    const EV_ID record_events_list[] = {EV_NAVI_SET_DUMP_AREA_SUCCESS, EV_NAVI_SET_DUMP_AREA_FAIL};
    EventBus evb(record_events_list, sizeof(record_events_list) / sizeof(EV_ID));
    recv_len = evb.WaitEvent(event_buffer, sizeof(event_buffer), 40000);
    if (recv_len > 0) {
        EvMsg ev_msg(event_buffer, recv_len);
        if (ev_msg.valid) {
            LOGD("receive event:%s, recv check", GetEventStr(ev_msg.id));
            if (ev_msg.id == EV_NAVI_SET_DUMP_AREA_SUCCESS) {
                // if (ev_msg.data_len > 0) {
                //     try {
                //         nlohmann::json json_data = nlohmann::json::parse(std::string((char*)ev_msg.data, ev_msg.data_len));
                //         LDCtrlCmd::AreaSetCtrl area_set_ctrl;
                        
                //         if (json_data.contains("dump_grass_areas") && json_data["dump_grass_areas"].is_array()) {
                //             area_set_ctrl.dump_grass_areas = json_data["dump_grass_areas"].get<std::vector<MapAreaJson::DumpArea>>();
                //         }
                    
                //         RemoteMapManager::Instance()->LoadMapDumpAreaToFile(area_set_ctrl.dump_grass_areas, area_set_ctrl.delete_dump_areas);
                //         MapStatus::MappingTask task = MapStatus::current_mapping_task();
                //         task.mapping_dump_pending = 1;
                //         MapStatus::current_mapping_task = task;
                //         FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
                //         EventBusService::Instance()->SendEvent(EV_APP_UPDATE_DUMP_AREA);
                //         LOGD("recv check dump area ok!!!");
                //     } catch (const nlohmann::json::exception& e) {
                //         LOGE("JSON parse error: %s", e.what());
                //         LOGE("Received data: %s", std::string((char*)ev_msg.data, ev_msg.data_len).c_str());
                //     }
                // }
                
                nlohmann::json root_json = nlohmann::json::parse(ev_msg.data);
                LOGD("EV_NAVI_SET_DUMP_AREA_SUCCESS:%s, ", root_json.dump(2).c_str());
                auto dump_grass_areas = root_json["dump_grass_areas"].get<std::vector<MapAreaJson::DumpArea>>();
                RemoteMapManager::Instance()->LoadMapDumpAreaToFile(dump_grass_areas, area_set_ctrl.delete_dump_areas);

                MapStatus::MappingTask task = MapStatus::current_mapping_task();
                task.mapping_dump_pending = 1;
                MapStatus::current_mapping_task = task;
                EventBusService::Instance()->SendEvent(EV_APP_UPDATE_DUMP_AREA);

                if (RemoteMapManager::Instance()->BuildIotMapTarGz() == true) {
                    MapAreaJson::MapAreaInfo map_area_info;
                    RemoteMapManager::Instance()->GetMapAreaInfo(map_area_info);
                    FileParamInfo::cur_used_area_id = map_area_info.area_id; // 避免上报的area_id与文件里的不一致；
                    LOGD("FileParamInfo::cur_used_area_id = %s",FileParamInfo::cur_used_area_id().c_str());
                    FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
                    LOGD("recv check dump area ok!!!");
                } else {
                    LOGE("CheckDumpArea build iot map tar gz failed");
                }
            } else if (ev_msg.id == EV_NAVI_SET_DUMP_AREA_FAIL) {
                MapStatus::MappingTask task = MapStatus::current_mapping_task();
                task.mapping_dump_pending = 2;
                MapStatus::current_mapping_task = task;
                LOGD("recv check dump area fail!!!");
            }
        }
    } else {
        LOGD("recv check dump area timeout!!!");
    }
}

int MapHandle::exec_handle(LDCtrlCmd::BridgeMappingCtrl data) {
    if (data.state == BuildBridgeStr[REMOTE_BUILD_BRIDGE_INIT]) {
        EventBusService::Instance()->SendEvent(EV_APP_START_REMOTE_CTRL_BUILD_BRIDGE);
        ReplyBuildMapCmd("ctl_building_bridge", BuildBridgeStr[REMOTE_BUILD_BRIDGE_INIT]);
        StopUploadMappingPathThread();
        return 1;

    } else if (data.state == BuildBridgeStr[REMOTE_BUILD_BRIDGE_START]) {
        EventBusService::Instance()->SendEvent(EV_APP_INIT_REMOTE_CTRL_BUILD_BRIDGE);
        ReplyBuildMapCmd("ctl_building_bridge", BuildBridgeStr[REMOTE_BUILD_BRIDGE_START]);
        StopUploadMappingPathThread();
        return 1;

    } else if (data.state == BuildBridgeStr[REMOTE_BUILD_BRIDGE_PROCESS]) {
        Json::Value speed;
        speed["speed_v"] = data.speed_v;
        speed["speed_w"] = data.speed_w;
        EventBusService::Instance()->SendEvent(EV_REMOTE_CTRL, (const char *)speed.toStyledString().c_str(), speed.toStyledString().size());
        return 1;

    } else if (data.state == BuildBridgeStr[REMOTE_BUILD_BRIDGE_CONTINUE]) {
        EventBusService::Instance()->SendEvent(EV_APP_START_REMOTE_CTRL_BUILD_BRIDGE);
        ReplyBuildMapCmd("ctl_building_bridge", BuildBridgeStr[REMOTE_BUILD_BRIDGE_CONTINUE]);
        return 1;

    } else if (data.state == BuildBridgeStr[REMOTE_BUILD_BRIDGE_STOP]) {
        EventBusService::Instance()->SendEvent(EV_APP_STOP_REMOTE_CTRL_BUILD_BRIDGE);
        ReplyBuildMapCmd("ctl_building_bridge", BuildBridgeStr[REMOTE_BUILD_BRIDGE_STOP]);
        StopUploadMappingPathThread();
        LOGI("stop control building_bridge\n");
        return 1;

    } else if (data.state == BuildBridgeStr[REMOTE_BUILD_BRIDGE_DONE]) {
        EventBusService::Instance()->SendEvent(EV_NAVI_END_CREATE_EBGIDGE);
        ReplyBuildMapCmd("ctl_building_bridge", BuildBridgeStr[REMOTE_BUILD_BRIDGE_DONE]);
        StopUploadMappingPathThread();
        LOGI("finish control building_bridge. send EV_NAVI_END_CREATE_EBGIDGE\n");
        return 1;

    } else if (data.state == BuildBridgeStr[DELETE_BRIDGE]) {
        if (data.id.size() > 0) {
            // 删除电子桥关联的倒草区
            MapAreaJson::MapAreaInfo map_area_info;
            bool dump_grass_areas_changed = false;  // 操作倒草区域时，需要发送事件给导航
            RemoteMapManager::Instance()->GetMapAreaInfo(map_area_info);
            for (auto itor : data.id) {
                int delete_id = itor;
                for (auto target_element = map_area_info.dump_grass_areas.begin(); target_element != map_area_info.dump_grass_areas.end();) {
                    auto target_id = target_element->eid;
                    if (target_id == delete_id) {
                        LOGD("DELETE_BRIDGE eid[%d] dump_grass_areas erase id[%d]",target_element->eid,target_element->id);
                        target_element = map_area_info.dump_grass_areas.erase(target_element);
                        dump_grass_areas_changed = true;
                    } else {
                        ++target_element;
                    }
                }
            }
            if (dump_grass_areas_changed) {
                LOGI("dump_grass_areas_changed, send event EV_APP_UPDATE_DUMP_AREA");
                EventBusService::Instance()->SendEvent(EV_APP_UPDATE_DUMP_AREA);

                char area_time_str[32] = {0};
                uint64_t now = GetSystemTick();
                tm *t = GetSystemLocalTime(now);
                snprintf(area_time_str, sizeof(area_time_str), "%02d%02d%02d%02d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
                map_area_info.area_id = std::string(area_time_str);
                RemoteMapManager::Instance()->SaveMapAreaInfo(map_area_info);

                if (RemoteMapManager::Instance()->BuildIotMapTarGz() == true) {
                    FileParamInfo::cur_used_area_id = map_area_info.area_id; // 避免上报的area_id与文件里的不一致；
                    LOGD("DELETE_BRIDGE FileParamInfo::cur_used_area_id = %s",FileParamInfo::cur_used_area_id().c_str());
                    FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
                    EventBusService::Instance()->SendEvent(EV_SAVE_CONFIG_TO_NVS);
                } else {
                    LOGE("DELETE_BRIDGE build iot map tar gz failed");
                }
            }
                
            nlohmann::json id_json;
            id_json["id"] = data.id;
            std::string data_json = id_json.dump();
            EventBusService::Instance()->SendEvent(EV_NAVI_DELETE_EBRIDGE, (char *)data_json.c_str(), data_json.size());
            ReplyBuildMapCmd("ctl_building_bridge", BuildBridgeStr[DELETE_BRIDGE]);
            LOGI("app delete elec_bridge\n");
            return 1;
        }
    }
    
    return -1;
}

int MapHandle::exec_handle(LDCtrlCmd::BorderMappingCtrl data) {
    if (data.state == BuildBorderStr[REMOTE_BUILD_BORDER_INIT]) {
        StopUploadMappingPathThread();
        EventBusService::Instance()->SendEvent(EV_APP_INIT_EDIT_MAP);
        ReplyBuildMapCmd("ctl_building_border", BuildBorderStr[REMOTE_BUILD_BORDER_INIT]);
        return 1;

    } else if (data.state == BuildBorderStr[REMOTE_BUILD_BORDER_START]) {
        StopUploadMappingPathThread();
        EventBusService::Instance()->SendEvent(EV_APP_START_EDIT_MAP);
        ReplyBuildMapCmd("ctl_building_border", BuildBorderStr[REMOTE_BUILD_BORDER_START]);
        return 1;

    } else if (data.state == BuildBorderStr[REMOTE_BUILD_BORDER_PROCESS]) {
        Json::Value speed;
        speed["speed_v"] = data.speed_v;
        speed["speed_w"] = data.speed_w;
        EventBusService::Instance()->SendEvent(EV_REMOTE_CTRL, (const char *)speed.toStyledString().c_str(), speed.toStyledString().size());
        return 1;

    } else if (data.state == BuildBorderStr[REMOTE_BUILD_BORDER_STOP]) {
        EventBusService::Instance()->SendEvent(EV_APP_STOP_EDIT_MAP);
        ReplyBuildMapCmd("ctl_building_border", BuildBorderStr[REMOTE_BUILD_BORDER_STOP]);
        StopUploadMappingPathThread();
        LOGI("stop control building_border\n");
        return 1;

    } else if (data.state == BuildBorderStr[REMOTE_BUILD_BORDER_DONE]) {
        EventBusService::Instance()->SendEvent(EV_APP_EDIT_MAP_DONE);
        ReplyBuildMapCmd("ctl_building_border", BuildBorderStr[REMOTE_BUILD_BORDER_DONE]);
        StopUploadMappingPathThread();
        return 1;

    } else if (data.state == BuildBorderStr[REMOTE_BUILD_BORDER_POINT_START]) {
        Json::Value pose;
        pose["x"] = data.x;
        pose["y"] = data.y;
        EventBusService::Instance()->SendEvent(EV_APP_START_GO_EDIT_MAP_POINT, (const char *)pose.toStyledString().c_str(), pose.toStyledString().size());
        ReplyBuildMapCmd("ctl_building_border", BuildBorderStr[REMOTE_BUILD_BORDER_POINT_START]);
        return 1;

    } else if (data.state == BuildBorderStr[REMOTE_BUILD_BORDER_POINT_STOP]) {
        EventBusService::Instance()->SendEvent(EV_APP_STOP_GO_EDIT_MAP_POINT);
        ReplyBuildMapCmd("ctl_building_border", BuildBorderStr[REMOTE_BUILD_BORDER_POINT_STOP]);
        return 1;

    } else if (data.state == BuildBorderStr[REMOTE_BUILD_BORDER_RESTART]) {
        StopUploadMappingPathThread();
        EventBusService::Instance()->SendEvent(EV_APP_STOP_EDIT_MAP);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        EventBusService::Instance()->SendEvent(EV_APP_INIT_EDIT_MAP);
        ReplyBuildMapCmd("ctl_building_border", BuildBorderStr[REMOTE_BUILD_BORDER_RESTART]);
        return 1;

    } else if (data.state == BuildBorderStr[REMOTE_BUILD_BORDER_REGION]) {
        if (data.points.size() > 0) {
            nlohmann::json points;
            points["points"] = data.points;
            std::string data_json = points.dump();
            EventBusService::Instance()->SendEvent(EV_APP_SET_EDIT_MAP_REGION, (char *)data_json.c_str(), data_json.size());
            ReplyBuildMapCmd("ctl_building_border", BuildBorderStr[REMOTE_BUILD_BORDER_REGION]);
            return 1;
        }
    }

    LOGE("ctl_building_border data error\n");
    return -1;
}

int MapHandle::exec_handle(LDCtrlCmd::MowRegularCtrl data) {
    LOGD("===========exec_handle(LDCtrlCmd::MowRegularCtrl)===========");

    PlanManager::Instance()->LoadPlanToFile(data.timezone, data.timezone_sec, data.appointment, data.no_disturb, data.delete_appointment, data.delete_no_disturb);
    return 1;
}

int MapHandle::exec_handle(LDCtrlCmd::MultiMapCtl data) {
    LOGD("===========exec_handle(LDCtrlCmd::MultiMapCtl)===========, sub_cmd:%s, id:%d", data.sub_cmd.c_str(), data.id);

    if (data.sub_cmd == "save_map") {
        if (MULTI_MAP_MANAGER->PackCurrentMap(MapStatus::multi_maps_info_file_path) == 0) {
            MapStatus::multi_maps_info_file_name = std::filesystem::path(MapStatus::multi_maps_info_file_path).filename().string();
            if (MULTI_MAP_MANAGER->SaveCurrentMap() == 0) {
                Json::Value read_map_info;
                bool ret = JsoncppParseRead::ReadFileToJson(MULTI_MAP_LIST_INFO, read_map_info);
                if (ret) {
                    if (read_map_info.isMember("map_list") && read_map_info["map_list"].isArray()) {
                        for (uint32_t i = 0; i < read_map_info["map_list"].size(); i++) {
                            // TODO:当前备份地图仅支持备份一张地图，所以只取第一个
                            MapStatus::MultiMapsInfo multi_maps_data;
                            MapStatus::MapListInfo map_list_info(read_map_info["map_list"][i]);
                            multi_maps_data.map_list.push_back(map_list_info);
                            MapStatus::cur_used_multi_map_md5 = map_list_info.md5;
                            MapStatus::sub_multi_map_state = UPLOAD_IN_PROGRESS;
                            MapStatus::multi_maps_info = multi_maps_data;
                            return 1;
                        }
                    }
                }
            }
        } else {
            LOGE("PackCurrentMap failed");
        }
    } else if (data.sub_cmd == "delete_map") {
        if (data.id >= 0) {
            if (MULTI_MAP_MANAGER->DeleteMap(data.id) == 0) {
                nlohmann::json root_json;
                try {
                    std::ifstream area_file(MULTI_MAP_LIST_INFO);
                    area_file >> root_json;
                    area_file.close();
                } catch (nlohmann::json::exception &e) {
                    LOGE("parse get remote forbid data error");
                    root_json = {{"map_list", nlohmann::json::array()}};
                }
                MapStatus::multi_maps_info = root_json;
                MapStatus::sub_multi_map_state = UPLOAD_NOT_NEEDED;
                return 1;
            }
        }
    } else if (data.sub_cmd == "restore_map") {
        if (data.id >= 0) {
            if (MULTI_MAP_MANAGER->ParaseMap(data.id) == 0) {
                // TODO:还原地图成功后等待导航加载完成，上传地图
                if (MULTI_MAP_MANAGER->LoadMap(data.id) == 0) {
                    EventBusService::Instance()->SendEvent(EV_LOAD_MAP);
                    return 1;
                }
            }
        }
    } else if (data.sub_cmd == "update_map") {
        if (data.id >= 0) {
            if (MULTI_MAP_MANAGER->PackCurrentMap(MapStatus::multi_maps_info_file_path, data.id) == 0) {
                MapStatus::multi_maps_info_file_name = std::filesystem::path(MapStatus::multi_maps_info_file_path).filename().string();
                if (MULTI_MAP_MANAGER->SaveCurrentMap() == 0) {
                    Json::Value read_map_info;
                    bool ret = JsoncppParseRead::ReadFileToJson(MULTI_MAP_LIST_INFO, read_map_info);
                    if (ret) {
                        if (read_map_info.isMember("map_list") && read_map_info["map_list"].isArray()) {
                            for (uint32_t i = 0; i < read_map_info["map_list"].size(); i++) {
                                MapStatus::MultiMapsInfo multi_maps_data;
                                MapStatus::MapListInfo map_list_info(read_map_info["map_list"][i]);
                                multi_maps_data.map_list.push_back(map_list_info);
                                MapStatus::cur_used_multi_map_md5 = map_list_info.md5;
                                MapStatus::sub_multi_map_state = UPLOAD_IN_PROGRESS;
                                MapStatus::multi_maps_info = multi_maps_data;
                                return 1;
                            }
                        }
                    }
                }
            }
        }
    }

    return -1;
}