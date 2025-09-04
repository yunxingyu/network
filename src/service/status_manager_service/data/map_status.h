#pragma once

/**
 * @file map_status.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 建图相关属性状态
 * @version 0.1
 * @date 2025-09-04
 * 
 * @copyright Copyright (c) 2025 深圳乐动机器人版权所有
 * 
 */

#include <nlohmann/json.hpp>
#include <string>
#include <cstdint>
#include "param_monitor.h"
#include "mower_def.h"

namespace MapStatus {

// 建图任务类型枚举
typedef enum {
    BUILD_MAP_MANUAL = 0,       // 遥控建图
    BUILD_MAP_AUTO = 1,         // ACC建图
    BUILD_FORBOD = 2,           // 遥控建禁区
    BUILD_BRIDGE = 3,           // 遥控建电子桥
    BUILD_EDIT_MAP = 4,         // 遥控编辑地图
    BUILD_UNKNOWN = 99,         // 未知类型
} MappingType;

const std::string MappingTypeStr[] = {
    "mapping_map",
    "mapping_map",
    "mapping_forbod",
    "mapping_bridge",
    "mapping_edit",
    "mapping_unknown",
};

const std::string MappingSubStateStr[] = {
    "idle", 
    "acc_mapping", 
    "ctrl_mapping", 
    "forbid_mapping", 
    "bridge_mapping", 
    "border_mapping", 
    "point", 
    "free_control", 
    "sub_max"
};

// 建图任务结构体
struct MappingTask {
    uint64_t mapping_task_id;               // 任务ID，无任务为0
    MappingType mapping_type;               // 建图类型
    MOWER_SUB_STATUS mapping_sub_state;     // 建图子状态
    int mapping_map_acc_sta;                // 是否ACC，0或1
    int mapping_map_pending;                // 路径闭合等待确认，0或1
    int mapping_bridge_startable;           // 是否可开始，0或1（电子桥专用）
    int mapping_bridge_stopable;            // 是否可停止，0或1（电子桥专用）
    int mapping_border_startable;           // 边界编辑是否可开始，0或1
    int mapping_border_stopable;            // 边界编辑是否可停止，0或1
    
    MappingTask() : 
    mapping_task_id(0), 
    mapping_type(MappingType::BUILD_UNKNOWN), 
    mapping_sub_state(MOWER_SUB_STATUS::MS_SUB_MAX),
    mapping_map_acc_sta(0), 
    mapping_map_pending(0), 
    mapping_bridge_startable(0), 
    mapping_bridge_stopable(0), 
    mapping_border_startable(0), 
    mapping_border_stopable(0) {}

    // 添加比较操作符
    bool operator!=(const MappingTask& other) const {
        return mapping_task_id != other.mapping_task_id ||
               mapping_type != other.mapping_type ||
               mapping_sub_state != other.mapping_sub_state ||
               mapping_map_acc_sta != other.mapping_map_acc_sta ||
               mapping_map_pending != other.mapping_map_pending ||
               mapping_bridge_startable != other.mapping_bridge_startable ||
               mapping_bridge_stopable != other.mapping_bridge_stopable ||
               mapping_border_startable != other.mapping_border_startable ||
               mapping_border_stopable != other.mapping_border_stopable;
    }
    
    bool operator==(const MappingTask& other) const {
        return !(*this != other);
    }
};

// 序列化支持
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    MappingTask, 
    mapping_task_id, 
    mapping_type, 
    mapping_sub_state, 
    mapping_map_acc_sta, 
    mapping_map_pending, 
    mapping_bridge_startable, 
    mapping_bridge_stopable, 
    mapping_border_startable, 
    mapping_border_stopable
)

// 建图任务相关
extern ParamMonitor<MappingTask> current_mapping_task;      // 当前建图任务
extern ParamMonitor<int> mapping_task_changed;              // 建图任务变化标志
// extern ParamMonitor<int> mapping_type;                      // 建图类型
// extern ParamMonitor<int> mapping_sub_state;                 // 建图子状态
// extern ParamMonitor<int> mapping_map_acc_sta;               // 是否ACC
// extern ParamMonitor<int> mapping_map_pending;               // 路径闭合等待确认
// extern ParamMonitor<int> mapping_bridge_startable;          // 电子桥是否可开始
// extern ParamMonitor<int> mapping_bridge_stopable;           // 电子桥是否可停止
// extern ParamMonitor<int> mapping_border_startable;          // 边界编辑是否可开始
// extern ParamMonitor<int> mapping_border_stopable;           // 边界编辑是否可停止
// extern ParamMonitor<uint64_t> mapping_time;                 // 时间戳
// extern ParamMonitor<uint64_t> mapping_task_id;              // 任务ID

// 函数声明
void on_init();

void get_all_status(nlohmann::json& root_json);

void get_changed_status(nlohmann::json& root_json);

}