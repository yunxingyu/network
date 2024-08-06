#pragma once

/**
 * @file iot_protocol.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief AWS指令协议序列化
 * @version 0.1
 * @date 2024-08-02
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>

namespace Aws
{

namespace Iot
{

namespace AwsProtocol
{

/**
 * cmd == "volume_Set"
 */
struct VolumeSet{
    int volume;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(VolumeSet, volume)


}
}
}