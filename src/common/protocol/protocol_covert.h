#pragma once

#include "protocol_covert_base.h"
#include "protocol_covert_json.h"
#include <memory>

namespace Protocol
{

enum class EU_ProtocolCovertType: std::uint8_t
{
    COVERT_TYPE_NONE = 0,  // 无效协议
    COVERT_TYPE_JSON       // JSON协议
};

enum class EU_IotCmd: std::uint8_t
{
    IOT_CMD_NONE = 0,       // 无效命令
    IOT_CMD_VOLUME_SET,     // 音量设置
    IOT_CMD_DISTRIBUTE_NET, // 网络配置
};

#define COVERT_FUN(T) [](std::shared_ptr<ProtocolCovertBase> covert_base, ProtocolAnyType& protocol_data, const char* data, int len) { \
    T stru_data; \
    if(!covert_base->covert_to_protocol(data, len, stru_data)) { \
        return false; \
    } \
    \
    protocol_data = stru_data; \
    return true; \
} \

class ProtocolCovert
{
public:
    ProtocolCovert() {
        covert_map_ = {
            {EU_IotCmd::IOT_CMD_VOLUME_SET, COVERT_FUN(VolumeConfig)},
            {EU_IotCmd::IOT_CMD_DISTRIBUTE_NET, COVERT_FUN(DistributionNet)}
        };
    }

    bool CovertToProtocolData(const EU_IotCmd& iot_cmd, const EU_ProtocolCovertType& covert_type, const char* data, std::uint32_t len, ProtocolAnyType& protocol_data)
    {
        std::shared_ptr<ProtocolCovertBase> covert_base_ptr = CreateCovertObj(covert_type);
        if(covert_base_ptr == nullptr){
            return false;
        }

        auto itor = covert_map_.find(iot_cmd);
        if (itor != covert_map_.end())
        {
            return itor->second(covert_base_ptr, protocol_data, data, len);
        }
        
        return false;
    }

    std::shared_ptr<ProtocolCovertBase> CreateCovertObj(const EU_ProtocolCovertType& covert_type)
    {
        if(covert_type == EU_ProtocolCovertType::COVERT_TYPE_JSON) {
            return std::make_shared<ProtocolCovertJson>();
        }

        return nullptr;
    }

private:
    std::map<EU_IotCmd, std::function<bool(std::shared_ptr<ProtocolCovertBase>, ProtocolAnyType&, const char*, int)> > covert_map_;
};

}
