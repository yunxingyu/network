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
    int volume;     // 音量
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(VolumeConfig, volume)

/**
 * @brief 割草参数设置
 */
struct MowConfig
{
    int mow_count; // 割草次数
    int mow_mode;  // 割草模式
    int cutter_height; // 割草高度
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowConfig, mow_count, mow_mode, cutter_height)

/**
 * @brief 雨量回充设置
 */
struct RainConfig
{
    int rain_switch;   // 雨量回充开启
    int rain_continue_time; // 断点续割时间
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RainConfig, rain_switch, rain_continue_time)

/**
 * @brief 防丢开关
 */
struct AntiLossSwitch
{
    int anti_loss_switch; // 防丢开关
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(AntiLossSwitch, anti_loss_switch)

/**
 * @brief 日志开关
 */
struct LogSwitch
{
    int log_switch; // 日志开关
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(LogSwitch, log_switch)

/**
 * @brief 室内开关
 */
struct IndoorSwitch
{
    int indoor_switch; // 室内开关
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(IndoorSwitch, indoor_switch)


/**
 * @brief 语言设置：S3服务有效
 */
// 1中文，2英语，3德语，4意大利语，5西班牙语，6澳大利亚语
enum class Language
{
    CHINESE = 1,    // 中文
    ENGLISH = 2,    // 英语
    GERMAN = 3,     // 德语
    ITALIAN = 4,    // 意大利语    
    SPANISH = 5,    // 西班牙语
    AUSTRALIAN = 6, // 澳大利亚语
};

#if IOT_PLATFORM == AWS_IOT
/*******S3服务有效 ******/
struct VoiceSet
{
    Language music_package;       //
    std::string category;   // S3桶名称
    std::string music_url;
    std::string music_md5;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(VoiceSet, music_package, category, music_url, music_md5)
#else
struct VoiceSet
{
}
#endif
}