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

#define MACHIN_INFO_FILE "/oem/bin/sys_data/factory/machine_info.json"
namespace MachineInfo
{

extern std::string dev_sn;   //设备SN
extern std::string url_prefix;  // 公司后台环境变量

#if IOT_PLATFORM == AWS_IOT
extern ParamMonitor<std::string> aws_iot_host;  //aws_iot 主机host
extern ParamMonitor<int> aws_iot_port;          //aws_iot 端口
extern ParamMonitor<std::string> aws_cert_path;  //aws_iot 证书路径
extern ParamMonitor<std::string> aws_key_path;  //aws_iot 密钥路径
extern ParamMonitor<std::string> aws_ca_path;  //aws_iot CA路径
#endif

void on_init();

bool UpdateUrlPrefix(const std::string& new_url);

}