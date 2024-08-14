#pragma once

#include "protocol_covert_base.h"
#include <nlohmann/json.hpp>
#include <iostream>

#define JSON_TO_PROTOCOL(protocol_data, str_data) \
    try{ \
        nlohmann::json root_json = nlohmann::json::parse(str_data); \
        protocol_data = root_json; \
    } \
    catch (nlohmann::json::parse_error& e){ \
        std::cout << "parse service protocol error: " << e.what() << std::endl; \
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
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, VolumeConfig& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowConfig& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, RainConfig& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, AntiLossSwitch& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, LogSwitch& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, IndoorSwitch& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }
   
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, VoiceSet& protocol_data)
    {
#if IOT_PLATFORM == AWS_IOT
        JSON_TO_PROTOCOL(protocol_data, data)
#else
        return true;
#endif
    }

    // 任务
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskGlobalStart& protocol_data)
    {
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskAreaStart& protocol_data)
    {
        return true;
    }
    
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskPause& protocol_data)
    {
        return true;
    }
    
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskContinue& protocol_data)
    {
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowRegular& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowPoint& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }
    
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ReqAllPath& protocol_data)
    {
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ChargeStart& protocol_data)
    {
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ChargePause& protocol_data)
    {
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ChargeContinue& protocol_data)
    {
        return true;
    }

    // 地图
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MappingStart& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MappingSwitchModel& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MappingStop& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, GetAllMappingPath& protocol_data)
    {
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, AreaSet& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, DeleteMap& protocol_data)
    {
        return true;
    }

    // 其他
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, OtaStart& protocol_data)
    {
#if IOT_PLATFORM == AWS_IOT
        JSON_TO_PROTOCOL(protocol_data, data)
#else
        return true;
#endif
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinInput& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinCodeReset& protocol_data)
    {
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, LocalTime& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, FactoryReset& protocol_data)
    {
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, FindDev& protocol_data)
    {
        return true;
    }

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, RemoteControl& protocol_data)
    {
        JSON_TO_PROTOCOL(protocol_data, data)
    }

};

}