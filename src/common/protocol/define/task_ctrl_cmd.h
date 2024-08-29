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
 * @brief 预约割草
*/
// 预约割草信息
struct MowRegularInfo  
{
    int start_time; // 开始时间
    int end_time;   // 结束时间
    int active;     // 是否激活
    int unlock;     // 是否解锁
    int repeat;     // 重复
    int week;       // 周几
    int work_mode;  // 工作模式
    int cutter_height;  // 割草高度
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowRegularInfo, start_time, end_time, active, unlock, repeat, week, work_mode, cutter_height)
struct MowRegular
{
    int timezone_sec; // 时区
    std::vector<MowRegularInfo> value; // 定时割草信息
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowRegular, timezone_sec, value)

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
    PAUSE_MOW_TASK,         // 暂停割草
    CONTINUE_TASK,          // 继续割草
    REQ_ALL_PATH,           // 请求全量路径
    START_NAV_TASK,         // 开始定点导航
    START_CHARGE_TASK,      // 开始回充
    PAUSE_CHARGE_TASK,      // 暂停回充
};

/**
 * @brief 任务数据
 */
struct TaskData{
    std::optional<MowRegular> mow_regular;
    std::optional<MowPoint> mow_point;
};

/*
* @brief 任务控制数据
*/
struct MowTaskCtrl
{
    TaskCtrlCmd task_cmd;   // 任务控制命令
    TaskData task_data;     // 任务数据
};

}

#pragma pack(pop)  // 1字节对齐