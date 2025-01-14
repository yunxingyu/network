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
    std::vector<std::array<int, 2>> vertexs;       // 禁区坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ForbidArea, id, vertexs)


struct CustomArea
{   
    int  id;            // 禁区标识
    std::string name;   // 草地名称
    int cutter_height;   // 切割高度
    int mow_count;      // 割草次数
    int mow_mode;       // 割草模式
    int mow_order;      // 割草顺序
    std::vector<std::array<int, 2>> vertexs;       // 禁区坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(CustomArea, id, name, cutter_height, mow_count, mow_mode, mow_order, vertexs)

struct AreaInfo
{
    std::vector<CustomArea> custom_areas;  // 自定义区域信息
    std::vector<ForbidArea> forbid_areas;  // 禁区信息
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(AreaInfo, custom_areas, forbid_areas)

extern int elec;          //(0-100)剩余电量%
extern ParamMonitor<int> err_code;      //错误码
extern ParamMonitor<int> event_code;    //事件码
extern ModAntiLossPose anti_loss_pose;  //防丢位置信息
extern ParamMonitor<std::string> active_area;         //当前任务活动区域

extern ParamMonitor<int> anti_loss_radius;
extern ParamMonitor<int> rtk_move_sta;

void change_anti_loss_pose();

void on_init();

void get_all_status(nlohmann::json& root_json);

void get_changed_status(nlohmann::json& root_json);

void set_rtk_move_sta(int value);
void set_anti_loss_radius(int value);

}