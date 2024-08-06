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

namespace ServiceProtocol
{

/**
 * @brief 配网
 */
struct DistributionNet
{
    std::string uuid; // 用户唯一标识
    std::string ssid; // 网络名称
    std::string password; // 网络密码
};

/**
 * @brief 语音设置
 */
struct VolumeConfig
{
    int volume;
};

} // namespace name




