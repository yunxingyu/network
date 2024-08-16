#pragma once

/**
 * @file dev_param_info.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备参数信息
 * @version 0.1
 * @date 2024-08-09
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include "param_monitor.h"

namespace DevParamInfo
{

// 版本信息
struct FwVersion
{
    /* data */
    std::string system_version; // 系统版本
    int main_board;             // 主板
    int exten_board;            // 扩展板
    int rtk_base;               // RTK基座
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(FwVersion, system_version, main_board, exten_board, rtk_base)

/**
 * @brief 防丢开启位置信息
 */
struct Pose2d
{
    double x;
    double y;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Pose2d, x, y)

struct PoseGps
{
    double lon;
    double lat;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(PoseGps, lon, lat)

struct PoseInfo
{
    int pose_type;
    Pose2d pose2d;
    PoseGps posegps;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(PoseInfo, pose_type, pose2d, posegps)

extern std::string dev_sn;                  // 设备序列号
extern ParamMonitor<int> dev_pin;           // 设备pin码
extern ParamMonitor<int> user_id;           // 用户id
extern ParamMonitor<int> mow_count;         //割草次数
extern ParamMonitor<int> mow_mode;          //割草模式
extern ParamMonitor<int> cutter_height;     //割草高度
extern ParamMonitor<int> volume;            //语音音量
extern ParamMonitor<int> music_package;     //语音包语言
extern ParamMonitor<int> rain_continue_time;    //断点续割时间
extern ParamMonitor<int> log_switch;        //日志上传
extern ParamMonitor<int> indoor_switch;     //室内模式
extern ParamMonitor<int> anti_loss_switch;  //防丢模式
extern ParamMonitor<int> rain_switch;       //雨水检测
extern PoseInfo anti_loss_pose;             //防丢位置信息
extern FwVersion fw_version;               //固件版本

#if IOT_PLATFORM == AWS_IOT
extern ParamMonitor<std::string> aws_iot_host;  //aws_iot 主机host
extern ParamMonitor<int> aws_iot_port;          //aws_iot 端口
extern ParamMonitor<std::string> aws_cert_path;  //aws_iot 证书路径
extern ParamMonitor<std::string> aws_key_path;  //aws_iot 密钥路径
extern ParamMonitor<std::string> aws_ca_path;  //aws_iot CA路径
#endif

void on_init();

/**
 * @brief 获取所有状态
 * @param root_json 
 */
void get_all_status(nlohmann::json& root_json);

/**
 * @brief 获取变化状态
 * @param root_json 
 */
void get_changed_status(nlohmann::json& root_json);

}