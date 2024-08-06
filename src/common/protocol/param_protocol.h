#pragma once

/**
 * @file param_protocol.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备参数信息协议
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <tuple>
#include <map>
#include <variant>

#include "param_defined.h"

namespace ParamProtocol
{

// 音量
PARAM_REGISTER(ParamVolume, int)

// 语言
PARAM_REGISTER(ParamMusicPackage, int)

// 日志开启
PARAM_REGISTER(ParamLogSwitch, int)

// 室内模式
PARAM_REGISTER(ParamInDoorSwitch, int)

// 防丢模式
PARAM_REGISTER(ParamAntiLossSwitch, int)

// 割草参数配置
PARAM_REGISTER(ParamMowConfig, MowConfig)

// 雨水参数配置
PARAM_REGISTER(ParamRainConfig, RainConfig)

// 硬件版本
PARAM_REGISTER(ParamFwConfig, FwConfig)


// 注册所有配置参数类型
PARAM_ALL_REGISTER(ParamVolume, ParamMusicPackage, ParamLogSwitch,
                        ParamInDoorSwitch, ParamAntiLossSwitch, ParamMowConfig,
                        ParamRainConfig, ParamFwConfig)

}