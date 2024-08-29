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
#include "data_common.h"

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

struct MapTimeInfo
{
    int map_data_time;
    int map_edge_path_time;

    bool operator==(const MapTimeInfo& new_val)
    {
        if(map_data_time == new_val.map_data_time &&
            map_edge_path_time == new_val.map_edge_path_time){
            return true;
        }
        return false;
    }

    bool operator!=(const MapTimeInfo& new_val)
    {
        if(map_data_time == new_val.map_data_time &&
            map_edge_path_time == new_val.map_edge_path_time){
            return false;
        }
        return true;
    }
};

extern std::string dev_sn;                  // 设备序列号
extern ParamMonitor<int> dev_pin;           // 设备pin码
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
extern ModAntiLossPose anti_loss_pose;             //防丢位置信息
extern FwVersion fw_version;                //固件版本
extern ParamMonitor<int> factory_reset;    //恢复出厂设置

extern ParamMonitor<MapTimeInfo> cur_map_time;          //当前地图
extern ParamMonitor<int> cur_forbidden_time;     //地图禁入区域

extern ParamMonitor<MapTimeInfo> uploaded_map_time;  //已上传地图
extern ParamMonitor<int> uploaded_forbidden_time;     //已上传地图禁入区域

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