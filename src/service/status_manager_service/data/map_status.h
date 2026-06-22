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
#include <nlohmann/detail/macro_scope.hpp>
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"

namespace MapStatus {

/**
 * @brief 建图任务子类型
 * 
 */
const std::string MappingTypeStr[] = {
    "mapping_null",
    "mapping_map",
    "mapping_map",
    "mapping_forbid",
    "mapping_bridge",
    "mapping_edit",
    "mapping_dump",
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
    "dump_mapping",
    "grass_dumping",
    "relocating",
    "sub_max"
};

// 建图任务结构体
struct MappingTask {
    uint64_t mapping_task_id;               // 任务ID，无任务为0
    MS_SUB_TASK mapping_type;               // 建图类型
    MOWER_SUB_STATUS mapping_sub_state;     // 建图子状态
    int mapping_map_acc_sta;                // 是否ACC，0或1
    int mapping_map_pending;                // 路径闭合等待确认，0或1
    int mapping_bridge_startable;           // 是否可开始，0或1（电子桥专用）
    int mapping_bridge_stopable;            // 是否可停止，0或1（电子桥专用）
    int mapping_bridge_in_dump_region;      // 是否入侵倒草区，0或1（电子桥专用）
    int mapping_border_startable;           // 边界编辑是否可开始，0或1
    int mapping_border_stopable;            // 边界编辑是否可停止，0或1
    int mapping_dump_pending;               // 倒草区域等待确认，1成功，0失败
    int mapping_dump_highlight;             // 是否允许高亮创建倒草区按键
    
    MappingTask() : 
    mapping_task_id(0), 
    mapping_type(MS_SUB_TASK::MSST_NULL), 
    mapping_sub_state(MOWER_SUB_STATUS::MS_SUB_NULL),
    mapping_map_acc_sta(0), 
    mapping_map_pending(0), 
    mapping_bridge_startable(0), 
    mapping_bridge_stopable(0), 
    mapping_bridge_in_dump_region(0),
    mapping_border_startable(0), 
    mapping_border_stopable(0),
    mapping_dump_pending(0),
    mapping_dump_highlight(0)
    {}

    // 添加比较操作符
    bool operator!=(const MappingTask& other) const {
        return mapping_task_id != other.mapping_task_id ||
               mapping_type != other.mapping_type ||
               mapping_sub_state != other.mapping_sub_state ||
               mapping_map_acc_sta != other.mapping_map_acc_sta ||
               mapping_map_pending != other.mapping_map_pending ||
               mapping_bridge_startable != other.mapping_bridge_startable ||
               mapping_bridge_stopable != other.mapping_bridge_stopable ||
               mapping_bridge_in_dump_region != other.mapping_bridge_in_dump_region ||
               mapping_border_startable != other.mapping_border_startable ||
               mapping_border_stopable != other.mapping_border_stopable ||
               mapping_dump_pending != other.mapping_dump_pending ||
               mapping_dump_highlight != other.mapping_dump_highlight;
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
    mapping_bridge_in_dump_region,
    mapping_border_startable, 
    mapping_border_stopable,
    mapping_dump_pending,
    mapping_dump_highlight
)

// 建图任务相关
extern ParamMonitor<MappingTask> current_mapping_task;      // 当前建图任务
extern ParamMonitor<int> mapping_task_changed;              // 建图任务变化标志

// 多地图列表信息
struct MapListInfo {
    int id;                         // 地图列表id
    std::string map_id;             // 地图id
    std::string map_file_name;      // 地图文件名
    std::string md5;                // 地图md5
    uint64_t time_stamp;            // 时间戳

    MapListInfo() : id(0), map_id(""), map_file_name(""), md5(""), time_stamp(0) {}

    MapListInfo(const Json::Value& json) : id(json["id"].asInt()), map_id(json["map_id"].asString()), map_file_name(json["map_file_name"].asString()), md5(json["md5"].asString()), time_stamp(json["time_stamp"].asUInt64()) {}

    bool operator==(const MapListInfo& other) const {
        return id == other.id && map_id == other.map_id && map_file_name == other.map_file_name && md5 == other.md5 && time_stamp == other.time_stamp;
    }
    bool operator!=(const MapListInfo& other) const {
        return !(*this == other);
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MapListInfo, id, map_id, map_file_name, md5, time_stamp)

struct MultiMapsInfo {
    std::vector<MapListInfo> map_list;
    
    bool operator==(const MultiMapsInfo& other) const {
        return map_list == other.map_list;
    }
    
    bool operator!=(const MultiMapsInfo& other) const {
        return !(*this == other);
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MultiMapsInfo, map_list)
extern ParamMonitor<MultiMapsInfo> multi_maps_info;         // 多地图信息
extern std::string multi_maps_info_file_path;               // 多地图信息文件路径
extern std::string multi_maps_info_file_name;               // 多地图信息文件名
extern ParamMonitor<std::string> cur_used_multi_map_md5;     // 当前使用的多地图id
extern ParamMonitor<std::string> has_uploaded_multi_map_md5; // 已经上传的多地图id
extern ParamMonitor<int> sub_multi_map_state;               // 子多地图文件上传状态
extern ParamMonitor<int> multi_maps_changed;                // 多地图状态变化标志

// 函数声明
void on_init();

void get_all_status(nlohmann::json& root_json);

void get_changed_status(nlohmann::json& root_json);

}