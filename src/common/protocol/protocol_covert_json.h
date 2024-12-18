#pragma once

#include "protocol_covert_base.h"
#include "ld_log.h"
#include <nlohmann/json.hpp>
#include <iostream>

using namespace LDCtrlCmd;

#define JSON_TO_PROTOCOL(protocol_data, str_data) \
    try{ \
        nlohmann::json root_json = nlohmann::json::parse(str_data); \
        protocol_data = root_json; \
    } \
    catch (nlohmann::json::parse_error& e){ \
        LOGE("parse service protocol error: %s", e.what()); \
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
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    // 参数
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ParamSet& protocol_data)
    {
        LOGD("ParamSet cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        try{
            nlohmann::json root_json = nlohmann::json::parse(data);
            if(EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET == cmd)
            {
                if(root_json.contains("volume")){
                    protocol_data.volume = root_json["volume"].get<int>();
                }
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG == cmd)
            {
                // {"mow_count":1,"mow_mode":0,"cutter_height":60}
                if(root_json.contains("mow_count")){
                    protocol_data.mow_count = root_json["mow_count"].get<int>();
                }
                if(root_json.contains("mow_mode")){
                    protocol_data.mow_mode = root_json["mow_mode"].get<int>();
                }
                if(root_json.contains("cutter_height")){
                    protocol_data.cutter_height = root_json["cutter_height"].get<int>();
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
                protocol_data.anti_loss_switch = std::atoi(data);
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_LOG_SWITCH == cmd)
            {
                protocol_data.log_switch = std::atoi(data);
                
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_INDOOR_SWITCH == cmd)
            {
                protocol_data.indoor_switch = std::atoi(data);
                LOGD("covert_to_protocol indoor_switch: [%d]", std::atoi(data));
            }
            else if(EU_IotCmd::IOT_CMD_CONFIG_DRC_SWITCH == cmd)
            {
                 protocol_data.drc_switch = std::atoi(data);
            }
#if 0
            if(root_json.contains("volume")){
                protocol_data.volume = root_json["volume"].get<int>();
            }
            if(root_json.contains("mow_count")){
                protocol_data.mow_count = root_json["mow_count"].get<int>();
            }
            if(root_json.contains("mow_mode")){
                protocol_data.mow_mode = root_json["mow_mode"].get<int>();
            }
            if(root_json.contains("cutter_height")){
                protocol_data.cutter_height = root_json["cutter_height"].get<int>();
            }
            if(root_json.contains("ctl_rainer")){
                // {"ctl_rainer":{"continue_time":10800,"switch":1}} // devlop 分支协议
                protocol_data.rain_switch = root_json["ctl_rainer"]["switch"].get<int>();
                protocol_data.rain_continue_time = root_json["ctl_rainer"]["continue_time"].get<int>();
            }
            if(root_json.contains("rain_continue_time")){
                protocol_data.rain_continue_time = root_json["rain_continue_time"].get<int>();
            }
            if(root_json.contains("anti_loss_switch")){
                protocol_data.anti_loss_switch = root_json["anti_loss_switch"].get<int>();
            }
            if(root_json.contains("log_switch")){
                protocol_data.log_switch = root_json["log_switch"].get<int>();
            }
            if(root_json.contains("indoor_switch")){
                protocol_data.indoor_switch = root_json["indoor_switch"].get<int>();
            }
            if(root_json.contains("drc_switch")){
                std::cout << "drc_switch: " << root_json["drc_switch"].get<int>() << std::endl;
                protocol_data.drc_switch = root_json["drc_switch"].get<int>();
            }
#endif
            return true;
        }
        catch (nlohmann::json::parse_error& e){
            std::cout << "parse service param protocol error: " << e.what() << std::endl;
        }
        LOGE("covert_to_protocol error recv msg: [%s]", data);
        return false;
    }
    
    // 语音
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, VoiceSet& protocol_data)
    {
        LOGD("VoiceSet. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
#if IOT_PLATFORM == AWS_IOT
        JSON_TO_PROTOCOL(protocol_data, data)
#else
        return true;
#endif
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
                nlohmann::json root_json = nlohmann::json::parse(data);
                protocol_data.task_data.mow_area_ids = root_json.dump();
                LOGD("mow_area_ids: %s", root_json.dump().c_str());
            }catch (nlohmann::json::parse_error& e){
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
        case EU_IotCmd::IOT_CMD_TASK_MOW_REGULAR:
            protocol_data.task_cmd = TaskCtrlCmd::MOW_REGULAR;
            try{
                nlohmann::json root_json = nlohmann::json::parse(data);
                protocol_data.task_data.mow_regular = root_json.dump();
            }catch (nlohmann::json::parse_error& e){
                std::cout << "parse service task protocol error: " << e.what() << std::endl;
                return false;
            }
            break;
        case EU_IotCmd::IOT_CMD_TASK_MOW_POINT:
            protocol_data.task_cmd = TaskCtrlCmd::START_NAV_TASK;
            try{
                nlohmann::json root_json = nlohmann::json::parse(data);
                protocol_data.task_data.mow_point = root_json;
            }catch (nlohmann::json::parse_error& e){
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
        default:
            return false;
        }
        return true;
    }

    // 地图
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MappingCtrl &protocol_data) {
        LOGD("protocol_data. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        // if (len > 0) {
        //     try {
        //         // recv msg: {"state":"build_map_init","speed_v":0,"speed_w":0,"timestamp":54305731}
        //         // recv msg: {"state":"build_map_remote_to_acc","speed_v":0,"speed_w":0,"timestamp":54311184}
        //         // recv msg: {"state":"build_map_acc","speed_v":0,"speed_w":0,"timestamp":54371403}
        //         // recv msg: {"state":"build_map_continue_acc","speed_v":0,"speed_w":0,"timestamp":54362476}
        //         // recv msg: {"state":"build_map_pause","speed_v":0,"speed_w":0,"timestamp":54331150}
        //         nlohmann::json root_json = nlohmann::json::parse(data);
        //         if (root_json.contains("mapping_type")) {
        //             protocol_data.mapping_type = root_json["mapping_type"];
        //         }
        //         if (root_json.contains("cmd")) {
        //             protocol_data.stop_type = root_json["cmd"];
        //         }
        //     } catch (nlohmann::json::parse_error &e) {
        //         std::cout << "parse service task protocol error: " << e.what() << std::endl;
        //         return false;
        //     }
        // }
        // switch (cmd) {
        // case EU_IotCmd::IOT_CMD_MAPPING:
        //     protocol_data.ctrl_cmd = MappingCtrlCmd::START;
        //     break;
        // case EU_IotCmd::IOT_CMD_MAPPING_STOP:
        //     protocol_data.ctrl_cmd = MappingCtrlCmd::STOP;
        //     break;
        // case EU_IotCmd::IOT_CMD_MAPPING_SWITCH:
        //     protocol_data.ctrl_cmd = MappingCtrlCmd::SWITCH;
        //     break;
        // case EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH:
        //     protocol_data.ctrl_cmd = MappingCtrlCmd::GET_ALL_PATH;
        //     break;
        // default:
        //     return false;
        // }
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ForbidMappingCtrl &protocol_data) {
        LOGD("protocol_data. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, AreaSetCtrl& protocol_data)
    {
        LOGD("protocol_data. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, DeleteMap& protocol_data)
    {
        LOGD("DistributionNet. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        return true;
    }

    // 其他
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, OtaStart& protocol_data)
    {
        LOGD("OtaStart. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
#if IOT_PLATFORM == AWS_IOT
        JSON_TO_PROTOCOL(protocol_data, data)
#else
        return true;
#endif
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinInput& protocol_data)
    {
        LOGD("PinInput. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinCodeReset& protocol_data)
    {
        LOGD("PinCodeReset. cmd:%d[0x%x] recv msg: [%s] len:%d ...", static_cast<int>(cmd), static_cast<int>(cmd), data, len);
        JSON_TO_PROTOCOL(protocol_data, data)
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, LocalTime& protocol_data)
    {
        LOGD("LocalTime recv msg: %s", data);
        JSON_TO_PROTOCOL(protocol_data, data)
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
        // LOGD("RemoteControl recv msg: %s", data);
        JSON_TO_PROTOCOL(protocol_data, data)
    }

};

}