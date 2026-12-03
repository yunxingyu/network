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

#pragma pack(push, 1)  // 1字节对齐
namespace LDCtrlCmd
{

/**
 * @brief OTA升级：S3服务有效
 */
#if IOT_PLATFORM == AWS_IOT
/*****S3服务有效********/
struct OtaStart
{
    std::string url; // 升级包地址
    std::string category; // S3桶名称
    std::string version; // 版本号
    std::string md5; // MD5
    int silent_upgrade;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(OtaStart, url, category, version, md5, silent_upgrade)
#else
struct OtaStart
{
};
#endif

/**
 * @brief 验证PIN码
 */
struct PinInput{
    int pin_code; // PIN码
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(PinInput, pin_code)

/**
 * @brief 重置PIN码
 */
struct PinCodeReset
{
    PinCodeReset(){
        pin_code = 0;
    };

    int pin_code; // PIN码
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(PinCodeReset, pin_code)

struct LocalTime
{
    int time_zone;  // 时区
    int year;       // 年
    int month;      // 月   
    int day;        // 日
    int hour;       // 时
    int minute;     // 分
    int second;     // 秒
    int week;       // 周几
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(LocalTime, time_zone, year, month, day, hour, minute, second, week)

/**
 * @brief 出厂重置
 */
struct FactoryReset
{
};


/**
 * @brief 查找设备
 */
struct FindDev
{};

/**
 * @brief 远程控制
 */
struct RemoteControl
{
    int speed_v; // 线速度
    int speed_w; // 角速度
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RemoteControl, speed_v, speed_w)

/**
 * @brief 用户解绑
 */
struct UserUnbind
{};

/**
 * @brief 清除RTK状态
 */
struct ClearRTKMove
{
    int is_move;//0:无移动，非0：移动
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClearRTKMove, is_move)

/**
 * @brief 清除错误码
 */
struct ClearErrCode
{};

/**
 * @brief 清除事件码
 */
struct ClearEveCode
{};
/**
 * @brief 算法产测
 */
struct AlgorithmFactoryTest
{};

/**
 * @brief 安全栅栏
 */
struct AntiLossRadius
{
    int radius;
};

// 退出遥控模式
struct ExitRemote
{
    /* data */
};


struct MowRemote
{
    int cutter_height = -1;
    int cutter_ctl = -1;
};
//NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowRemote, cutter_height, cutter_ctl)

// 开始窝边草
struct NestMowStart
{
    int data;
};

// 停止窝边草
struct NestMowStop
{
    int data;
};

/**
 * @brief 远程推流控制：APP 通过 IoT 切换后端 / 启停推流
 */
struct RemoteStream
{
    std::string action;      // switch | start | stop | query
    std::string transport;   // p2p | kvs | self_webrtc | agora | zego（switch 时必填）
    std::string req_id;      // 可选：回执匹配用
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RemoteStream, action, transport, req_id)

/**
 * @brief 打边结构伸缩控制
 */
struct EdgeCutCtrl
{
    int edge_switch; // 打边摆臂开关 1:展开 2:收回
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(EdgeCutCtrl, edge_switch)

// maintenance_switch 指令数据
struct MaintenanceSwitchData
{
    int32_t status;                     // 维修模式开关状态 1:进入 0:退出
};
// maintenance_check 指令数据
struct MaintenanceCheckData
{
    std::string data;
};

// maintenance_ctrl 指令数据
struct MaintenanceCtrlData
{
    std::string sub;                    // 自检控制子指令，如 "motor_ctrl_open" 等
} ;

}

#pragma pack(pop)

