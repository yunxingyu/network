#pragma once

/**
 * @file appointment_info.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 预约任务信息
 * @version 0.1
 * @date 2024-08-09
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include "param_monitor.h"
#include <fstream>

namespace AppointmentInfo {

extern ParamMonitor<bool> appointment_changed;   //时间戳：app根据时间戳从S3拉取地图

void on_init();

/**
 * 预约任务状态更改调用
 */
void change_status();

/**
 * @brief 获取所有状态
 * @param root_json 
 */
void get_all_status(nlohmann::json& root_json);

/**
 * @brief 获取更改后的状态
 * @param root_json 
 */
void get_changed_status(nlohmann::json& root_json);

}
