#pragma once

#include "protocol_covert_base.h"
#include "ld_log.h"
#include <nlohmann/json.hpp>
#include <iostream>
#include "platform_type.h"

using namespace LDCtrlCmd;

#define JSON_TO_PROTOCOL(protocol_data, str_data, str_len) \
    try{ \
        nlohmann::json root_json = nlohmann::json::parse(str_data, str_data + str_len); \
        protocol_data = root_json; \
    } \
    catch (nlohmann::json::exception& e){ \
        LOGE("parse service protocol error: %s", e.what()); \
        return false; \
    } \
    catch (std::exception& e){ \
        LOGE("parse service protocol std error: %s", e.what()); \
        return false; \
    } \
    return true; \


namespace Protocol{

class ProtocolCovertJson : public ProtocolCovertBase
{
public:

    // 配置
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, DistributionNet& protocol_data)
    {
        LOGD("DistributionNet. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data, len)
    }

    // 参数
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ParamSet& protocol_data)
    {
        LOGD("ParamSet cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        try{
            nlohmann::json root_json = nlohmann::json::parse(data, data + len);
            if(EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET == cmd)
            {
                if(root_json.contains("volume")){
                    protocol_data.volume = root_json["volume"].get<int>();
                }
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG == cmd)
            {
                if(root_json.contains("mow_count")){
                    protocol_data.mow_count = root_json["mow_count"].get<int>();
                }
                if(root_json.contains("mow_mode")){
                    protocol_data.mow_mode = root_json["mow_mode"].get<int>();
                }
                if(root_json.contains("cutter_height")){
                    protocol_data.cutter_height = root_json["cutter_height"].get<int>();
                }
                if(root_json.contains("mow_head")){
                    protocol_data.mow_head = root_json["mow_head"].get<int>();
                }
                if(root_json.contains("rid_switch")){
                    protocol_data.rid_switch = root_json["rid_switch"].get<int>();
                }
                if(root_json.contains("enable_adaptive_head")){
                    protocol_data.enable_adaptive_head = root_json["enable_adaptive_head"].get<int>();
                }
                if(root_json.contains("nest_switch")){
                    protocol_data.nest_switch = root_json["nest_switch"].get<int>();
                }
                if (root_json.contains("work_mode")) {
                    protocol_data.work_mode = root_json["work_mode"].get<int>();
                }
                if (root_json.contains("mow_collect")) {
                    protocol_data.mow_collect = MowPatternParam{};
                    if (root_json["mow_collect"].contains("mow_count")) {
                        protocol_data.mow_collect->mow_count = root_json["mow_collect"]["mow_count"].get<int>();
                    }
                    if (root_json["mow_collect"].contains("cutter_level")) {
                        protocol_data.mow_collect->cutter_level = root_json["mow_collect"]["cutter_level"].get<int>();
                    }
                    if (root_json["mow_collect"].contains("mow_speed")) {
                        protocol_data.mow_collect->mow_speed = root_json["mow_collect"]["mow_speed"].get<int>();
                    }
                    if (root_json["mow_collect"].contains("path_space")) {
                        protocol_data.mow_collect->path_space = root_json["mow_collect"]["path_space"].get<int>();
                    }
                }
                if (root_json.contains("mow_sweep")) {
                    protocol_data.mow_sweep = MowPatternParam{};
                    if (root_json["mow_sweep"].contains("mow_count")) {
                        protocol_data.mow_sweep->mow_count = root_json["mow_sweep"]["mow_count"].get<int>();
                    }
                    if (root_json["mow_sweep"].contains("cutter_level")) {
                        protocol_data.mow_sweep->cutter_level = root_json["mow_sweep"]["cutter_level"].get<int>();
                    }
                    if (root_json["mow_sweep"].contains("mow_speed")) {
                        protocol_data.mow_sweep->mow_speed = root_json["mow_sweep"]["mow_speed"].get<int>();
                    }
                    if (root_json["mow_sweep"].contains("path_space")) {
                        protocol_data.mow_sweep->path_space = root_json["mow_sweep"]["path_space"].get<int>();
                    }
                }
                if (root_json.contains("mow_shred")) {
                    protocol_data.mow_shred = MowPatternParam{};
                    if (root_json["mow_shred"].contains("mow_count")) {
                        protocol_data.mow_shred->mow_count = root_json["mow_shred"]["mow_count"].get<int>();
                    }
                    if (root_json["mow_shred"].contains("cutter_level")) {
                        protocol_data.mow_shred->cutter_level = root_json["mow_shred"]["cutter_level"].get<int>();
                    }
                    if (root_json["mow_shred"].contains("mow_speed")) {
                        protocol_data.mow_shred->mow_speed = root_json["mow_shred"]["mow_speed"].get<int>();
                    }
                    if (root_json["mow_shred"].contains("path_space")) {
                        protocol_data.mow_shred->path_space = root_json["mow_shred"]["path_space"].get<int>();
                    }
                }
                if (root_json.contains("restore_default")) {
                    protocol_data.restore_default = root_json["restore_default"].get<int>();
                }
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_RAIN_CONFIG == cmd)
            {
               // {"continue_time":10800,"switch":1}
                if(root_json.contains("switch")){
                    protocol_data.rain_switch = root_json["switch"].get<int>();
                }
                if(root_json.contains("continue_time")){
                    protocol_data.rain_continue_time = root_json["continue_time"].get<int>();
                }
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_ANTI_LOSS == cmd)
            {
                if(root_json.contains("status")){
                    protocol_data.anti_loss_switch = root_json["status"].get<int>();
                    LOGD("recv bt data. covert_to_protocol anti_loss_switch: [%d]", std::atoi(data));
                }
                else {
                    protocol_data.anti_loss_switch = std::atoi(data);
                    LOGD("recv aws data. covert_to_protocol anti_loss_switch: [%d]", std::atoi(data));
                }   
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_LOG_SWITCH == cmd)
            {
                if(root_json.contains("status")){
                    protocol_data.log_switch = root_json["status"].get<int>();
                    LOGD("recv bt data. covert_to_protocol log_switch: [%d]", std::atoi(data));
                }
                else {
                    protocol_data.log_switch = std::atoi(data);
                    LOGD("recv aws data. covert_to_protocol log_switch: [%d]", std::atoi(data));
                }              
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_INDOOR_SWITCH == cmd)
            {
                if(root_json.contains("status")){
                    protocol_data.indoor_switch = root_json["status"].get<int>();
                    LOGD("recv bt data. covert_to_protocol indoor_switch: [%d]", std::atoi(data));
                }
                else {
                    protocol_data.indoor_switch = std::atoi(data);
                    LOGD("recv aws data. covert_to_protocol indoor_switch: [%d]", std::atoi(data));
                }
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_DRC_SWITCH == cmd)
            {
                if(root_json.contains("status")){
                    protocol_data.drc_switch = root_json["status"].get<int>();
                    LOGD("recv bt data. covert_to_protocol drc_switch: [%d]", std::atoi(data));
                }
                else {
                    protocol_data.drc_switch = std::atoi(data);
                    LOGD("recv aws data. covert_to_protocol drc_switch: [%d]", std::atoi(data));
                }
            }
            return true;
        }
        catch (nlohmann::json::exception& e){
            std::cout << "parse service param protocol error: " << e.what() << std::endl;
        }
        LOGE("covert_to_protocol error recv msg: [%s]", data);
        return false;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, NestParamSet &protocol_data) {
        LOGD("NestParamSet cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        try {
            nlohmann::json root_json = nlohmann::json::parse(data, data + len);
            if (EU_IotCmd::IOT_CMD_CONFIG_NEST_MOW_CONFIG == cmd) {
                if (root_json.contains("mow_count")) {
                    protocol_data.mow_count = root_json["mow_count"].get<int>();
                }
                if (root_json.contains("cutter_height")) {
                    protocol_data.cutter_height = root_json["cutter_height"].get<int>();
                }
                if (root_json.contains("pobctl_switch")) {
                    protocol_data.pobctl_switch = root_json["pobctl_switch"].get<int>();
                }
                if (root_json.contains("pobctl_level")) {
                    protocol_data.pobctl_level = root_json["pobctl_level"].get<int>();
                }
                if (root_json.contains("cutter_level")) {
                    protocol_data.cutter_level = root_json["cutter_level"].get<int>();
                }
            }
            return true;
        } catch (nlohmann::json::exception &e) {
            std::cout << "parse service param protocol error: " << e.what() << std::endl;
        }
        LOGE("covert_to_protocol error recv msg: [%s]", data);
        return false;
    }

    // 语音
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, VoiceSet& protocol_data)
    {
        LOGD("VoiceSet. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
            JSON_TO_PROTOCOL(protocol_data, data, len)
        } else {
            return true;
        }
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, GetAllProperty& protocol_data)
    {
        LOGD("GetAllProperty. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        return true;
    }

    // 任务
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskCtrl& protocol_data)
    {
        LOGD("MowTaskCtrl. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        switch (cmd){
        case EU_IotCmd::IOT_CMD_TASK_MOW_GLOBAL_START:
            protocol_data.task_cmd = TaskCtrlCmd::START_GLOBAL_MOW_TASK;
            break;
        case EU_IotCmd::IOT_CMD_TASK_MOW_AREA_START:
            protocol_data.task_cmd = TaskCtrlCmd::START_AREA_MOW_TASK;
            try{
                nlohmann::json root_json = nlohmann::json::parse(data, data + len);
                protocol_data.task_data.mow_area_ids = root_json.dump();
                LOGD("mow_area_ids: %s", root_json.dump().c_str());
            }catch (nlohmann::json::exception& e){
                std::cout << "parse service task protocol error: " << e.what() << std::endl;
                return false;
            }
            break;
        case EU_IotCmd::IOT_CMD_TASK_MOW_AREA_STOP:
            protocol_data.task_cmd = TaskCtrlCmd::STOP_AREA_MOW_TASK;
            break;
        case EU_IotCmd::IOT_CMD_TASK_MOW_PAUSE:
            protocol_data.task_cmd = TaskCtrlCmd::PAUSE_MOW_TASK;
            break;
        case EU_IotCmd::IOT_CMD_TASK_MOW_CONTINUE:
            protocol_data.task_cmd = TaskCtrlCmd::CONTINUE_TASK;
            break;
        case EU_IotCmd::IOT_CMD_TASK_MOW_STOP:
            protocol_data.task_cmd = TaskCtrlCmd::STOP_MOW_TASK;
            break;      
        case EU_IotCmd::IOT_CMD_TASK_STOP_MOW_POINT:
            protocol_data.task_cmd = TaskCtrlCmd::STOP_NAV_POINT_TASK;
            break;
        case EU_IotCmd::IOT_CMD_TASK_MOW_POINT:
            protocol_data.task_cmd = TaskCtrlCmd::START_NAV_TASK;
            try{
                nlohmann::json root_json = nlohmann::json::parse(data, data + len);
                protocol_data.task_data.mow_point = root_json;
            }catch (nlohmann::json::exception& e){
                std::cout << "parse service task protocol error: " << e.what() << std::endl;
                return false;
            }
            break;
        case EU_IotCmd::IOT_CMD_TASK_REQ_ALL_PATH:
            protocol_data.task_cmd = TaskCtrlCmd::REQ_ALL_PATH;
            break;
        case EU_IotCmd::IOT_CMD_TASK_CHARGE_START:
            protocol_data.task_cmd = TaskCtrlCmd::START_CHARGE_TASK;
            break;
        case EU_IotCmd::IOT_CMD_TASK_CHARGE_PAUSE:
            protocol_data.task_cmd = TaskCtrlCmd::PAUSE_CHARGE_TASK;
            break;
        case EU_IotCmd::IOT_CMD_TASK_MOW_RID_START:
            protocol_data.task_cmd = TaskCtrlCmd::START_RID_MOW_TASK;
            break;
        case EU_IotCmd::IOT_CMD_TASK_START_DUMP_GRASS:
            protocol_data.task_cmd = TaskCtrlCmd::START_DUMP_GRASS_TASK;
            break;
        case EU_IotCmd::IOT_CMD_TASK_STOP_DUMP_GRASS:
            protocol_data.task_cmd = TaskCtrlCmd::STOP_DUMP_GRASS_TASK;
            break;
        case EU_IotCmd::IOT_CMD_START_REGION_MOW:
            protocol_data.task_cmd = TaskCtrlCmd::START_REGION_MOW;
            try{
                nlohmann::json root_json = nlohmann::json::parse(data, data + len);
                protocol_data.task_data.mow_area_ids = root_json.dump();
            }catch (nlohmann::json::exception& e){
                std::cout << "TaskCtrlCmd::START_REGION_MOW parse service task protocol error: " << e.what() << std::endl;
                return false;
            }
            break;
        case EU_IotCmd::IOT_CMD_STOP_REGION_MOW:
            protocol_data.task_cmd = TaskCtrlCmd::STOP_REGION_MOW;
            break;
        case EU_IotCmd::IOT_CMD_MAP_DELETE_SUB_MAP:
            protocol_data.task_cmd = TaskCtrlCmd::DELETE_SUB_MAP;
            try {
                nlohmann::json root_json = nlohmann::json::parse(data, data + len);
                protocol_data.task_data.delete_sub_map = root_json;
            } catch (nlohmann::json::exception &e) {
                LOGE("parse service DeleteSubMap protocol error: %s", e.what());
                return false;
            }
            break;
        default:
            return false;
        }
        return true;
    }
    // 地图
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MappingCtrl &protocol_data) {
        LOGD("protocol_data. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        bool bret = false;
        if (len > 0) {
            try {
                protocol_data.state = "";
                protocol_data.speed_v = protocol_data.speed_w  = protocol_data.timestamp  = 0;
                nlohmann::json root_json = nlohmann::json::parse(data, data + len);
                if (root_json.contains("state")) {
                    protocol_data.state = root_json["state"];
                    bret = true;
                }
                if (root_json.contains("speed_v")) {
                    protocol_data.speed_v = root_json["speed_v"].get<int>();
                }
                if (root_json.contains("speed_w")) {
                    protocol_data.speed_w = root_json["speed_w"].get<int>();
                }
                if (root_json.contains("timestamp")) {
                    protocol_data.timestamp = root_json["timestamp"].get<int>();
                }
            } catch (nlohmann::json::exception &e) {
                LOGE("parse service MappingCtrl protocol error: %s", e.what());
                return false;
            }
        }
        return bret;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, DumpMappingCtrl &protocol_data) {
        LOGD("protocol_data. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        bool bret = false;
        if (len > 0) {
            try {
                protocol_data.state = "";
                protocol_data.speed_v = protocol_data.speed_w  = protocol_data.timestamp  = 0;
                nlohmann::json root_json = nlohmann::json::parse(data, data + len);
                if (root_json.contains("state")) {
                    protocol_data.state = root_json["state"];
                    bret = true;
                }
                if (root_json.contains("speed_v")) {
                    protocol_data.speed_v = root_json["speed_v"].get<int>();
                }
                if (root_json.contains("speed_w")) {
                    protocol_data.speed_w = root_json["speed_w"].get<int>();
                }
                if (root_json.contains("timestamp")) {
                    protocol_data.timestamp = root_json["timestamp"].get<int>();
                }
                if (root_json.contains("dump_grass_areas")) {
                    protocol_data.dump_grass_areas = root_json["dump_grass_areas"].get<std::vector<MapAreaJson::DumpArea>>();
                }
            } catch (nlohmann::json::exception &e) {
                LOGE("parse service DumpMappingCtrl protocol error: %s", e.what());
                return false;
            }
        }
        return bret;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ForbidMappingCtrl &protocol_data) {
        LOGD("protocol_data. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        bool bret = false;
        if (len > 0) {
            try {
                protocol_data.state = "";
                protocol_data.speed_v = protocol_data.speed_w  = protocol_data.timestamp  = 0;
                nlohmann::json root_json = nlohmann::json::parse(data, data + len);
                if (root_json.contains("state")) {
                    protocol_data.state = root_json["state"];
                    bret = true;
                }
                if (root_json.contains("speed_v")) {
                    protocol_data.speed_v = root_json["speed_v"].get<int>();
                }
                if (root_json.contains("speed_w")) {
                    protocol_data.speed_w = root_json["speed_w"].get<int>();
                }
                if (root_json.contains("timestamp")) {
                    protocol_data.timestamp = root_json["timestamp"].get<int>();
                }
            } catch (nlohmann::json::exception &e) {
                std::cout << "parse service ForbidMappingCtrl protocol error: " << e.what() << std::endl;
                return false;
            }
        }
        return bret;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, AreaSetCtrl& protocol_data)
    {
        LOGD("protocol_data. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data, len)
    }
    
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, DeleteMap& protocol_data)
    {
        LOGD("DeleteMap. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ReqAllPath& protocol_data)
    {
        LOGD("ReqAllPath. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, StopAllTasks& protocol_data)
    {
        LOGD("StopAllTasks. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, BridgeMappingCtrl& protocol_data)
    {
        LOGD("BridgeMappingCtrl. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        bool bret = false;
        if (len > 0) {
            try {
                protocol_data.state = "";
                protocol_data.speed_v = protocol_data.speed_w  = protocol_data.timestamp  = 0;
                nlohmann::json root_json = nlohmann::json::parse(data, data + len);
                if (root_json.contains("state")) {
                    protocol_data.state = root_json["state"];
                    bret = true;
                }
                if (root_json.contains("speed_v")) {
                    protocol_data.speed_v = root_json["speed_v"].get<int>();
                }
                if (root_json.contains("speed_w")) {
                    protocol_data.speed_w = root_json["speed_w"].get<int>();
                }
                if (root_json.contains("timestamp")) {
                    protocol_data.timestamp = root_json["timestamp"].get<int>();
                }
                if (root_json.contains("id")) {
                    protocol_data.id = root_json["id"].get<std::vector<int>>();
                }
            } catch (nlohmann::json::exception &e) {
                LOGE("parse service BridgeMappingCtrl protocol error: %s", e.what());
                return false;
            }
        }
        return bret;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, BorderMappingCtrl& protocol_data)
    {
        LOGD("BorderMappingCtrl. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        bool bret = false;
        if (len > 0) {
            try {
                protocol_data.state = "";
                protocol_data.speed_v = protocol_data.speed_w  = protocol_data.timestamp  = 0;
                nlohmann::json root_json = nlohmann::json::parse(data, data + len);
                if (root_json.contains("state")) {
                    protocol_data.state = root_json["state"];
                    bret = true;
                }
                if (root_json.contains("speed_v")) {
                    protocol_data.speed_v = root_json["speed_v"].get<int>();
                }
                if (root_json.contains("speed_w")) {
                    protocol_data.speed_w = root_json["speed_w"].get<int>();
                }
                if (root_json.contains("timestamp")) {
                    protocol_data.timestamp = root_json["timestamp"].get<int>();
                }
                if (root_json.contains("x")) {
                    protocol_data.x = root_json["x"].get<int>();
                }
                if (root_json.contains("y")) {
                    protocol_data.y = root_json["y"].get<int>();
                }
                if (root_json.contains("points")) {
                    protocol_data.points = root_json["points"].get<std::vector<std::array<int, 2>>>();
                }
            } catch (nlohmann::json::exception &e) {
                LOGE("parse service BorderMappingCtrl protocol error: %s", e.what());
                return false;
            }
        }
        return bret;
    }

    // 其他
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, OtaStart& protocol_data)
    {
        LOGD("OtaStart. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
            JSON_TO_PROTOCOL(protocol_data, data, len)
        } else {
            return true;
        }
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinInput& protocol_data)
    {
        LOGD("PinInput. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data, len)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinCodeReset& protocol_data)
    {
        LOGD("PinCodeReset. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data, len)
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, LocalTime& protocol_data)
    {
        LOGD("LocalTime recv msg: %s", data);
        JSON_TO_PROTOCOL(protocol_data, data, len)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, FactoryReset& protocol_data)
    {
        LOGD("FactoryReset recv msg: %s", data);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, FindDev& protocol_data)
    {
        LOGD("FindDev recv msg: %s", data);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, RemoteControl& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data, len)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, UserUnbind &protocol_data) {
        LOGD("FactoryReset recv msg: %s", data);
        return true;
    }
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ClearRTKMove &protocol_data) {
        JSON_TO_PROTOCOL(protocol_data, data, len)
        LOGD("ClearRTKMove recv msg: %s", data);
        return true;
    }
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ClearErrCode &protocol_data) {
        LOGD("ClearErrCode recv msg: %s", data);
        return true;
    }
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ClearEveCode &protocol_data) {
        LOGD("ClearEveCode recv msg: %s", data);
        return true;
    }
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, AlgorithmFactoryTest &protocol_data) {
        LOGD("AlgorithmFactoryTest recv msg: %s", data);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, AntiLossRadius &protocol_data) {
        LOGD("AntiLossRadius recv msg: %s", data);
        try {
            nlohmann::json root_json = nlohmann::json::parse(data, data + len);
            if (root_json.contains("data")) {
                protocol_data.radius = root_json["data"].get<int>();
            }
            return true;
        } catch (nlohmann::json::exception &e) {
            LOGE("covert_to_protocol recv AntiLossRadius msg[%s], error[%s]", data, e.what());
        }
        return false;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ExitRemote &protocol_data){
        LOGD("ExitRemote recv msg: %s", data);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, NestMowStart &protocol_data){
        LOGD("NestMowStart recv msg: %s", data);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, NestMowStop &protocol_data){
        LOGD("NestMowStop recv msg: %s", data);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ReqAllMappingPath &protocol_data)
    {
        LOGD("ReqAllMappingPath recv msg: %s", data);
        try {
            nlohmann::json root_json = nlohmann::json::parse(data, data + len);
            if (root_json.contains("start_pos") && root_json["start_pos"].is_number_integer()) {
                protocol_data.start_pos = root_json.value("start_pos", 0);
                LOGD("protocol_data.start_pos: %d", protocol_data.start_pos);
            }
            return true;
        } catch (nlohmann::json::exception &e) {
            LOGE("covert_to_protocol recv ReqAllMappingPath msg[%s], error[%s]", data, e.what());
        }
        return false;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MaintenanceSwitchData &protocol_data){
        LOGD("MaintenanceSwitchData recv msg: %s", data);
        try {
            nlohmann::json root_json = nlohmann::json::parse(data);
            if (root_json.contains("status") && root_json["status"].is_number_integer()) {
                protocol_data.status = root_json.value("status", 0);
                LOGD("protocol_data.status: %d", protocol_data.status);
            }
            return true;
        } catch (nlohmann::json::exception &e) {
            LOGE("covert_to_protocol recv MaintenanceSwitchData msg[%s], error[%s]", data, e.what());
        }
        return false;
    } 

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MaintenanceCheckData &protocol_data)
    {
        LOGD("MaintenanceCheckData recv msg: %s", data);
        protocol_data.data = std::string(data,len);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MaintenanceCtrlData &protocol_data)
    {
        LOGD("MaintenanceCtrlData recv msg: %s", data);
        try {
            nlohmann::json root_json = nlohmann::json::parse(data);
            if (root_json.contains("sub") && root_json["sub"].is_string()) {
                protocol_data.sub = root_json["sub"].get<std::string>();
            }
            return true;
        } catch (nlohmann::json::exception &e) {
            LOGE("covert_to_protocol recv MaintenanceCtrlData msg[%s], error[%s]", data, e.what());
        }
        return false;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, CleanMode &protocol_data)
    {
        LOGD("CleanMode recv msg: %s", data);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MowRemote &protocol_data)
    {
        LOGD("MowRemote recv msg: %s", data);
        try {
            nlohmann::json root_json = nlohmann::json::parse(data, data + len);
            bool bret = false;
            if (root_json.contains("cutter_height")) {
                protocol_data.cutter_height = root_json["cutter_height"].get<int>();
                bret = true;
            }
            if (root_json.contains("cutter_ctl")) {
                protocol_data.cutter_ctl = root_json["cutter_ctl"].get<int>();
                bret = true;
            }
            return bret;
        } catch (nlohmann::json::exception &e) {
            LOGE("covert_to_protocol recv MowRemote msg[%s], error[%s]", data, e.what());
        }
        return false;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, DeviceConfig &protocol_data)
    {
        LOGD("DeviceConfig cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        try {
            nlohmann::json root_json = nlohmann::json::parse(data, data + len);
            if (root_json.contains("log_switch")) {
                protocol_data.log_switch = root_json["log_switch"].get<int>();
            }
            if (root_json.contains("indoor_switch")) {
                protocol_data.indoor_switch = root_json["indoor_switch"].get<int>();
            }
            if (root_json.contains("rain_switch")) {
                protocol_data.rain_switch = root_json["rain_switch"].get<int>();
            }
            if (root_json.contains("rain_continue_time")) {
                protocol_data.rain_continue_time = root_json["rain_continue_time"].get<int>();
            }
            if (root_json.contains("anti_loss_switch")) {
                protocol_data.anti_loss_switch = root_json["anti_loss_switch"].get<int>();
            }
            if (root_json.contains("anti_loss_radius")) {
                protocol_data.anti_loss_radius = root_json["anti_loss_radius"].get<int>();
            }

            if (root_json.contains("pobctl_switch")) {
                protocol_data.pobctl_switch = root_json["pobctl_switch"].get<int>();
            }
            if (root_json.contains("pobctl_level")) {
                protocol_data.pobctl_level = root_json["pobctl_level"].get<int>();
            }

            if (root_json.contains("volume")) {
                protocol_data.volume = root_json["volume"].get<int>();
            }

            if (root_json.contains("camera_switch")) {
                protocol_data.camera_switch = root_json["camera_switch"].get<int>();
            }

            if (root_json.contains("child_lock_switch")) {
                protocol_data.child_lock_switch = root_json["child_lock_switch"].get<int>();
            }
            return true;
        } catch (nlohmann::json::exception &e) {
            LOGE("covert_to_protocol recv DeviceConfig msg[%s], error[%s]", data, e.what());
        }
        return false;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, NetConfig &protocol_data) {
        LOGD("NetConfig recv msg: %s", data);
        try {
            nlohmann::json root_json = nlohmann::json::parse(data, data + len);
            if (root_json.contains("wifi_switch")) {
                protocol_data.wifi_switch = root_json["wifi_switch"].get<int>();
            }
            if (root_json.contains("fourg_switch")) {
                protocol_data.fourg_switch = root_json["fourg_switch"].get<int>();
            }
            return true;
        } catch (nlohmann::json::exception &e) {
            LOGE("covert_to_protocol recv NetConfig msg[%s], error[%s]", data, e.what());
        }
        return false;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MowRegularCtrl &protocol_data) {
        LOGD("MowRegularCtrl. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data, len)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MultiMapCtl &protocol_data) {
        LOGD("MultiMapCtl. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data, len)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, CtlRtkBaseSet &protocol_data) {
        LOGD("CtlRtkBaseSet cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        try {
            nlohmann::json root_json = nlohmann::json::parse(data, data + len);
            if (root_json.contains("rtk_base_state")) {
                protocol_data.rtk_base_state = root_json["rtk_base_state"].get<int>();
            }
            if (root_json.contains("nrtk_base_sdk")) {
                protocol_data.nrtk_base_sdk = root_json["nrtk_base_sdk"].get<int>();
            }

            return true;
        } catch (nlohmann::json::exception &e) {
            LOGE("covert_to_protocol recv CtlRtkBaseSet msg[%s], error[%s]", data, e.what());
        }
        return false;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ReqRtkBaseInfo &protocol_data) {
        LOGD("ReqRtkBaseInfo recv msg: %s", data);
        return true;
    }
    
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, SyncPosition &protocol_data) {
        LOGD("SyncPosition. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data, len)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, SetOpenLightInfo &protocol_data) {
        LOGD("SetOpenLightInfo recv msg: %s", data);
        JSON_TO_PROTOCOL(protocol_data, data, len)
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, EdgeCutCtrl &protocol_data) {
        LOGD("EdgeCutCtrl recv msg: %s", data);
        JSON_TO_PROTOCOL(protocol_data, data, len)
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, RemoteStream &protocol_data) {
        LOGD("RemoteStream cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data, len)
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ReqMpDataList &protocol_data) {
        LOGD("ReqMpDataList recv msg: %s", data);
        JSON_TO_PROTOCOL(protocol_data, data, len)
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, UploadMpDataFile &protocol_data) {
        LOGD("UploadMpDataFile recv msg: %s", data);
        JSON_TO_PROTOCOL(protocol_data, data, len)
        return true;
    }
};

}