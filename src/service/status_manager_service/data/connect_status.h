#pragma once

/**
 * @file connect_status.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备连接状态信息
 * @version 0.1
 * @date 2024-08-09
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include "param_monitor.h"
#include "system_utils.h"

namespace ConnectedStatus {

extern ParamMonitor<int> app_active;    //app激活状态，0：未激活，1：激活
extern ParamMonitor<int> iot_state;     //iot连接状态，0：未连接，1：连接
extern ParamMonitor<int> wifi_state;    //wifi连接状态，0：未连接，1：连接
extern ParamMonitor<int> net4g_state;   //4g连接状态，0：未连接，1：连接
extern ParamMonitor<int> bt_state;      //bt连接状态，0：未连接，1：连接
extern ParamMonitor<int> rtk_state;     //rtk信号强度，0：差，1：良好
extern ParamMonitor<int> bt_login_state; //蓝牙登录状态，0：未登录，1：登录

extern std::string net_4g_ipaddr;
extern std::string wifi_sta_ipaddr;
extern ParamMonitor<std::string> wifi_sta_ssid;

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

// /**
//  * @brief 查询IP地址
//  * @param root_json 
//  */
// void get_ipaddr(nlohmann::json& root_json);

}