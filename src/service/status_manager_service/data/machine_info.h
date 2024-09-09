#pragma once
/**
 * @file machine_info.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备机器信息
 * @version 0.1
 * @date 2024-09-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include "param_monitor.h"
#include <string>

namespace MachineInfo
{

extern std::string dev_sn;   //设备SN

#if IOT_PLATFORM == AWS_IOT
extern ParamMonitor<std::string> aws_iot_host;  //aws_iot 主机host
extern ParamMonitor<int> aws_iot_port;          //aws_iot 端口
extern ParamMonitor<std::string> aws_cert_path;  //aws_iot 证书路径
extern ParamMonitor<std::string> aws_key_path;  //aws_iot 密钥路径
extern ParamMonitor<std::string> aws_ca_path;  //aws_iot CA路径
#endif

void on_init();

}