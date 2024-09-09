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
#include "data_common.h"

namespace DevDataStatus {

struct ForbidArea
{
    int  id;            // 禁区标识
    std::string type;   // 禁区名称
    std::vector<std::array<int, 2>> vertexes;       // 禁区坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ForbidArea, id, type, vertexes)

struct AreaInfo
{
    std::vector<ForbidArea> forbid_areas;  // 禁区信息
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(AreaInfo, forbid_areas)

extern int elec;          //(0-100)剩余电量%
extern ParamMonitor<std::string> curpath;   //当前路径
extern ParamMonitor<int> err_code;      //错误码
extern ParamMonitor<int> event_code;    //事件码
extern ModAntiLossPose anti_loss_pose;  //防丢位置信息

extern bool need_send_area;      //是否需要发送禁区信息

void change_anti_loss_pose();

void on_init();

void get_all_status(nlohmann::json& root_json);

void get_changed_status(nlohmann::json& root_json);

}