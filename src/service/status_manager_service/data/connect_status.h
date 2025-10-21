#pragma once

/**
 * @file connect_status.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备连接状态信息
 * @version 0.2
 * @date 2024-08-09
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include "param_monitor.h"
#include "system_utils.h"

namespace ConnectedStatus {

extern ParamMonitor<int> app_online;        // app在线状态，0：未在线，1：在线
extern ParamMonitor<int> iot_state;         // iot连接状态，0：未连接，1：连接
extern ParamMonitor<int> wifi_state;        // wifi连接状态，0：未连接，1：连接
extern ParamMonitor<int> net4g_state;       // 4g连接状态，0：未连接，1：连接
extern ParamMonitor<int> bt_state;          // bt连接状态，0：未连接，1：连接
extern ParamMonitor<int> rtk_state;         // rtk信号强度，0：差，1：良好
extern ParamMonitor<int> rtk_move_state;    // rtk移动状态，0：未移动，1：移动
extern ParamMonitor<int> bt_login_state;    // 蓝牙登录状态，0：未校验PIN码通过，1：校验PIN码通过
extern ParamMonitor<int> wifi_switch;       // wifi开关，0：关闭，1：开启
extern ParamMonitor<int> net4g_switch;      // 4g开关，0：关闭，1：开启

extern ParamMonitor<std::string> wifi_sta_ssid;     // wifi名称
extern ParamMonitor<std::string> wifi_sta_ipaddr;   // wifi ip地址
extern std::string net_4g_ccid;                     // 4g ccid
extern std::string net_4g_ipaddr;                   // 4g ip地址
extern ParamMonitor<std::string> system_boot_time;  // 系统启动时间

void on_init();

/**
 * @brief 获取所有状态
 * @param root_json 
 */
void get_all_status(nlohmann::json& root_json);

/**
 * @brief 获取更改状态
 * @param root_json 
 */
void get_changed_status(nlohmann::json& root_json);

/**
 * @brief 设置rtk移动状态
 * @param value 0：未移动，1：移动
 * @param value 
 */
void set_rtk_move_sta(int value);

}