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

#include "task_protocol.h"
#include "map_protocol.h"
#include "config_protocol.h"
#include "ctrl_protocol.h"

namespace Protocol
{

#define REGISTER_PROTOCOL(...) \
    using ProtocolAnyType = std::variant<__VA_ARGS__>; \

//注册
REGISTER_PROTOCOL(DistributionNet, VolumeConfig, MowConfig, RainConfig, AntiLossSwitch, LogSwitch, IndoorSwitch, VoiceSet, 
    MowTaskGlobalStart, MowTaskAreaStart, MowTaskPause, MowTaskContinue, MowRegular, MowPoint, ReqAllPath, ChargeStart, ChargePause, ChargeContinue,
    MappingStart, MappingSwitchModel, MappingStop, GetAllMappingPath, AreaSet, DeleteMap, 
    OtaStart, PinInput, PinCodeReset, LocalTime, FactoryReset, FindDev, RemoteControl)

} // namespace name




