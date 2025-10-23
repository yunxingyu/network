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
#include <optional>

#pragma pack(push, 1)  // 1字节对齐

namespace LDCtrlCmd
{

/**
 * @brief 定点导航
 */
struct MowPoint
{
    int x; // x坐标
    int y; // y坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowPoint, x, y)

/**
 * @brief 任务控制
 */
enum class TaskCtrlCmd
{
    MOW_REGULAR,            // 预约割草
    START_GLOBAL_MOW_TASK,  // 开始全局割草
    START_AREA_MOW_TASK,    // 开始区域割草
    STOP_AREA_MOW_TASK,     // 停止区域割草
    PAUSE_MOW_TASK,         // 暂停割草
    CONTINUE_TASK,          // 继续割草
    REQ_ALL_PATH,           // 请求全量路径
    START_NAV_TASK,         // 开始定点导航
    START_CHARGE_TASK,      // 开始回充
    PAUSE_CHARGE_TASK,      // 暂停回充
    STOP_MOW_TASK,          // 停止割草
    STOP_NAV_POINT_TASK,    // 停止定点导航
    START_RID_MOW_TASK,     // 开始骑线割草
    START_DUMP_GRASS_TASK,  // 开始倒草
    STOP_DUMP_GRASS_TASK,   // 停止倒草
    START_REGION_MOW,       // 开启自动选区割草
    STOP_REGION_MOW,        // 停止自动选区割草
    DELETE_SUB_MAP,         // 删除子地图
};

struct DeleteSubMap {
    std::vector<std::array<int, 2>> point;        // 子地图坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(DeleteSubMap, point)

/**
 * @brief 任务数据
 */
struct TaskData{
    std::optional<std::string> mow_regular;
    std::optional<MowPoint> mow_point;
    std::optional<std::string> mow_area_ids;
    std::optional<DeleteSubMap> delete_sub_map;
};

/*
* @brief 任务控制数据
*/
struct MowTaskCtrl
{
    TaskCtrlCmd task_cmd;   // 任务控制命令
    TaskData task_data;     // 任务数据
};


// 请求所有路径
struct ReqAllPath
{
    /* data */
};

// 结束当前任务
struct StopAllTasks
{
    /* data */
};

// 请求建图所有路径
struct ReqAllMappingPath
{
    /* data */
    int start_pos;
};

// 清洁模式
struct CleanMode
{
    /* data */
};

}

#pragma pack(pop)  // 1字节对齐