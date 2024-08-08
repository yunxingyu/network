#pragma once

#include <string>

#define IOT_SERVICE_OBJ "iot_service"
#define PARAM_MANAGER_OBJ "param_manager"

enum class IotProtocolType: std::uint8_t
{
    IOT_PROTOCOL_TYPE_NONE = 0,  // 无效协议
    IOT_PROTOCOL_TYPE_JSON,      // JSON协议
    IOT_PROTOCOL_TYPE_BIN,       // 二进制协议
};

enum class IotCmd: std::uint8_t
{
    IOT_CMD_NONE = 0,       // 无效命令
    IOT_CMD_VOLUME_SET,     // 音量设置
    IOT_CMD_DISTRIBUTE_NET, // 网络配置
};

