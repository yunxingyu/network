#pragma once

/**
 * @file service_protocol.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备服务协议
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <string>
#include <nlohmann/json.hpp>
#include <variant>
#include "map_area_json.h"

#pragma pack(push, 1)  // 1字节对齐

namespace LDCtrlCmd
{
struct MappingCtrl {
    std::string state;
    int speed_v;
    int speed_w;
    int timestamp;
};

struct ForbidMappingCtrl {
    std::string state;
    int speed_v;
    int speed_w;
    int timestamp;
};

// 创建倒草区域
struct DumpMappingCtrl {
    std::string state;
    int speed_v;
    int speed_w;
    int timestamp;
    std::vector<MapAreaJson::DumpArea> dump_grass_areas;  // 倒草区域信息
};

struct BridgeMappingCtrl {
    std::string state;
    int speed_v;
    int speed_w;
    int timestamp;
    std::vector<int> id;
};

struct BorderMappingCtrl {
    std::string state;
    int speed_v;
    int speed_w;
    int timestamp;
    int x;
    int y;
    std::vector<std::array<int, 2>> points;
};

struct AreaSetCtrl {
    std::vector<MapAreaJson::RegionArea> region_areas;  // 自动划区信息
    std::vector<MapAreaJson::CustomArea> custom_areas;  // 自定义区域信息
    std::vector<MapAreaJson::ForbidArea> forbid_areas;  // 禁区信息
    std::vector<MapAreaJson::DumpArea> dump_grass_areas;// 倒草区域信息
    std::vector<MapAreaJson::RidArea> ridable_areas;    // 骑线区域信息
    std::vector<MapAreaJson::EdgeCuttingArea> edge_cutting_areas; // 打边区域信息
    
    std::vector<int> delete_custom_areas;
    std::vector<int> delete_forbid_areas;
    std::vector<int> delete_remote_forbid_areas;
    std::vector<int> delete_dump_areas;
    std::vector<int> delete_ridable_areas;
    std::vector<int> delete_edge_cutting_areas;
    std::vector<MapAreaJson::RestoreDefaultParam> restore_custom_areas;
    std::vector<MapAreaJson::RestoreDefaultParam> restore_region_areas;
    std::vector<MapAreaJson::RestoreDefaultParam> restore_ridable_areas;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    AreaSetCtrl,
    ridable_areas,
    region_areas,
    custom_areas,
    forbid_areas,
    dump_grass_areas,
    edge_cutting_areas,                
    delete_custom_areas,
    delete_forbid_areas,
    delete_remote_forbid_areas,
    delete_dump_areas,
    delete_ridable_areas,
    delete_edge_cutting_areas,
    restore_custom_areas, 
    restore_region_areas, 
    restore_ridable_areas              
)

struct DeleteMap
{};

/**
 * @brief 预约勿扰设置
 */
struct MowRegularCtrl {
    int timezone;               // 时区 东八区:8 东九区:9
    int timezone_sec;           // 时区秒数 对应的时区相对于0时区的秒数
    std::vector<MapAreaJson::PlanValue> appointment;    // 预约割草计划
    std::vector<MapAreaJson::PlanValue> no_disturb;     // 勿扰割草计划
    std::vector<int> delete_appointment;   // 删除预约割草计划
    std::vector<int> delete_no_disturb;    // 删除勿扰割草计划
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowRegularCtrl, timezone, timezone_sec, appointment, no_disturb, delete_appointment, delete_no_disturb)

/**
 * @brief 多地图控制
 */
struct MultiMapCtl {
    std::string sub_cmd;        // 指令类型 增删改查 'save_map' | 'restore_map' | 'delete_map' | 'update_map'
    int id;                     // 地图ID
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MultiMapCtl, sub_cmd, id)
/**
 * @brief 设置补光灯开关
 */
struct SetOpenLightInfo {
    int light_switch;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(SetOpenLightInfo, light_switch)
}

#pragma pack(pop)  // 1字节对齐
