#pragma once

/**
 * @file service_protocol.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备服务协议
 * @version 0.2
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <string>
#include <nlohmann/json.hpp>
#include <variant>

#include "config_ctrl_cmd.h"
#include "dev_ctrl_cmd.h"
#include "map_ctrl_cmd.h"
#include "task_ctrl_cmd.h"
namespace LDCtrlCmd
{

#define REGISTER_PROTOCOL(...) \
    using ProtocolAnyType = std::variant<__VA_ARGS__>; \

//注册
REGISTER_PROTOCOL (
    DistributionNet,
    ParamSet,
    VoiceSet,
    GetAllProperty,
    MowTaskCtrl,
    MappingCtrl,
    DumpMappingCtrl,
    BridgeMappingCtrl,
    BorderMappingCtrl,
    AreaSetCtrl,
    DeleteMap,
    OtaStart,
    PinInput,
    PinCodeReset,
    LocalTime,
    FactoryReset,
    FindDev,
    RemoteControl,
    ForbidMappingCtrl,
    ReqAllPath,
    StopAllTasks,
    UserUnbind,
    ClearRTKMove,
    ClearErrCode,
    ClearEveCode,
    AlgorithmFactoryTest,
    AntiLossRadius,
    ExitRemote,
    ReqAllMappingPath,
    MowRemote,
    NestParamSet,
    DeviceConfig,
    NetConfig,
    CleanMode,
    MultiMapCtl,
    NestMowStart,
    NestMowStop,
    MowRegularCtrl,
    CtlRtkBaseSet,
    ReqRtkBaseInfo,
    SyncPosition,
    SetOpenLightInfo,
    RemoteStream,
    EdgeCutCtrl,
    MaintenanceSwitchData,
    MaintenanceCheckData,
    MaintenanceCtrlData,
    ReqMpDataList,
    UploadMpDataFile
)

} // namespace name




