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

namespace Protocol
{

/**
 * @brief 开始全局割草割草
 */
struct MowTaskGlobalStart
{
};

/**
 * @brief 开始区域割草
 */
struct MowTaskAreaStart
{
};

/**
 * @brief 暂停割草
 */
struct MowTaskPause
{
};

/**
 * @brief 继续割草
 */
struct MowTaskContinue
{
};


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
 * @brief 请求全量路径
 */
struct ReqAllPath
{};

/**
 * @brief 开始回充
 */
struct ChargeStart
{
};

/**
 * @brief 暂停回充
 */
struct ChargePause
{
};

/**
 * @brief 继续回充
 */
struct ChargeContinue
{
};


}