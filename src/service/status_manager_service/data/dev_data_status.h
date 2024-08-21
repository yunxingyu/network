#pragma once

/**
 * @file appointment_info.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备其他状态
 * @version 0.1
 * @date 2024-08-09
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include "param_monitor.h"

namespace DevDataStatus {

extern ParamMonitor<int> map_time;      //时间戳：app根据时间戳从S3拉取地图
extern ParamMonitor<int> path_time;     //时间戳：app根据时间戳从S3拉取历史路径
extern ParamMonitor<int> elec;          //(0-100)剩余电量%
extern ParamMonitor<std::string> curpath;   //当前路径
extern ParamMonitor<int> err_code;      //错误码
extern ParamMonitor<int> event_code;    //事件码
extern bool need_send_his_path;         //是否需要上传历史路径

void on_init();

void get_all_status(nlohmann::json& root_json);

void get_changed_status(nlohmann::json& root_json);

}