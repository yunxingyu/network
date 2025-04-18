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
#include "dev_data_status.h"
#include "map_area_json.h"

#pragma pack(push, 1)  // 1字节对齐

namespace LDCtrlCmd
{

// 0-ACC; 1-遥控建图；2-遥控建禁区
enum class MappingType
{
    ACC = 0,
    REMOTE = 1,
    REMOTE_AREA = 2,
};

enum class MappingStopType
{
    STOP = 0,  // 停止建图
    STOP_AND_CHARGE,      // 停止并回充
};

enum class MappingCtrlCmd
{
    START = 0,  // 开始建图
    SWITCH,     // 切换建图模式
    STOP,       // 停止建图
    GET_ALL_PATH, // 获取所有建图数据
};
// struct MappingCtrl
// {
//     MappingCtrlCmd ctrl_cmd;  // 建图控制命令
//     MappingType mapping_type; // 建图类型
//     MappingStopType stop_type; // 停止建图类型
// };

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


struct AreaSetCtrl
{
    std::vector<MapAreaJson::CustomArea> custom_areas;  // 自定义区域信息
    std::vector<MapAreaJson::ForbidArea> forbid_areas;  // 禁区信息
    std::vector<int> delete_custom_areas;
    std::vector<int> delete_forbid_areas;
    std::vector<int> delete_remote_forbid_areas;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(AreaSetCtrl, custom_areas, forbid_areas, delete_custom_areas, delete_forbid_areas, delete_remote_forbid_areas)

struct RidableAreaSetCtrl
{
    std::vector<MapAreaJson::RidArea> ridable_areas;    // 骑线区域信息
    std::vector<int> delete_ridable_area;               // 删除骑线区域
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RidableAreaSetCtrl, ridable_areas, delete_ridable_area)

struct DeleteMap
{};


}

#pragma pack(pop)  // 1字节对齐
