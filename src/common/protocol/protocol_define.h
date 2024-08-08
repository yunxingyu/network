#pragma once

/**
 * @file service_protocol.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备服务协议
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <string>
#include <nlohmann/json.hpp>
#include <variant>

namespace Protocol
{

#define REGISTER_PROTOCOL(...) \
    using ProtocolAnyType = std::variant<__VA_ARGS__>; \

/**
 * @brief 配网
 */
struct DistributionNet
{
    std::string uuid; // 用户唯一标识
    std::string ssid; // 网络名称
    std::string password; // 网络密码
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(DistributionNet, uuid, ssid, password)

/**
 * @brief 语音设置
 */
struct VolumeConfig
{
    int volume;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(VolumeConfig, volume)


//注册
REGISTER_PROTOCOL(DistributionNet, VolumeConfig)

} // namespace name




