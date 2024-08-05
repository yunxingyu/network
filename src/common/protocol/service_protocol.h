#pragma once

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




