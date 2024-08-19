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

namespace LDCtrlCmd
{

// 0-ACC; 1-遥控建图；2-遥控建禁区
enum class MappingType
{
    ACC = 0,
    REMOTE = 1,
    REMOTE_BAN = 2,
};

enum class MappingStopType
{
    STOP = 0,  // 停止建图
    SAVE,      // 停止并保存建图
};

enum class MappingCtrlCmd
{
    START = 0,  // 开始建图
    SWITCH,     // 切换建图模式
    STOP,       // 停止建图
    GET_ALL_PATH, // 获取所有建图数据
};
struct MappingCtrl
{
    MappingCtrlCmd ctrl_cmd;  // 建图控制命令
    MappingType mapping_type; // 建图类型
    MappingStopType stop_type; // 停止建图类型
};

struct AreaSet
{
    std::string  custom_areas;  // 区域信息
    int  id;            // 区域标识
    std::string  vertexes;       // 区域坐标
    std::string  name;          // 区域名称
    int  mow_count;     // 割草次数
    int  mow_order;     // 割草顺序
    int  cutter_height; // 刀盘高度
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(AreaSet, custom_areas, id, vertexes, name, mow_count, mow_order, cutter_height)

struct DeleteMap
{};


}
