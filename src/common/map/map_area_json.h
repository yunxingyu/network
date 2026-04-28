#pragma once

#include <vector>
#include <nlohmann/json.hpp>

namespace MapAreaJson {

// 禁区
struct ForbidArea
{
    int  id;            // 禁区标识
    std::vector<std::array<int, 2>> vertexs;       // 禁区坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ForbidArea, id, vertexs)

// 工作模式独立参数,针对不同区域的集草、集碎草、集落叶三种模式
struct MowPatternParam {
    int mow_count;      // 割草次数
    int cutter_level;   // 刀盘转速
    int mow_speed;      // 行走速度
    int path_space;     // 弓子间距
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowPatternParam, mow_count, cutter_level, mow_speed, path_space)

struct RestoreDefaultParam {
    int id;
    int restore_default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RestoreDefaultParam, id, restore_default)

// 自定义区域
struct CustomArea {
    int  id;            // 禁区标识
    std::string name;   // 草地名称
    int cutter_height;  // 切割高度
    int mow_count;      // 割草次数
    int mow_mode;       // 割草模式
    int mow_order;      // 割草顺序
    int mow_head;       // 割草方向
    int enable_adaptive_head;   // 自适应角度开关
    int obstacle_avoid_level;   // 感知障碍物等级
    int visual_ignore_obstacle_switch;              // 感知障碍物开关
    std::vector<std::array<int, 2>> vertexs;        // 区域坐标
    MowPatternParam mow_collect;        // 集草参数
    MowPatternParam mow_sweep;          // 集落叶参数
    MowPatternParam mow_shred;          // 碎草参数
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(CustomArea, id, name, cutter_height, mow_count, mow_mode, mow_order, mow_head, 
    enable_adaptive_head, obstacle_avoid_level, visual_ignore_obstacle_switch, vertexs, mow_collect, mow_sweep, mow_shred)

// 远程禁区
struct RemoteForbidArea
{
    int  id;            // 禁区标识
    std::vector<std::array<int, 2>> vertexs;       // 禁区坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RemoteForbidArea, id, vertexs)

// 倒草区域
struct DumpArea {
    bool remote;        // 是否遥控创建的倒草区域
    int  eid;           // 倒草区电子桥id值
    int  id;            // 区域标识
    std::string name;   // 区域名称
    std::vector<std::array<int, 2>> vertexs;       // 坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(DumpArea, remote, eid, id, name, vertexs)

struct RegionArea
{
    int  id                           = 0;
    int  cutter_height                = 0;
    int  enable_adaptive_head         = 0;
    int  mow_count                    = 0;
    int  mow_head                     = 0;
    std::string name                  = "";
    int  obstacle_avoid_level         = 0;
    int  visual_ignore_obstacle_switch = 0;
    int  x                            = 0;
    int  y                            = 0;
    MowPatternParam mow_collect;        // 集草参数
    MowPatternParam mow_sweep;          // 集落叶参数
    MowPatternParam mow_shred;          // 碎草参数
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    RegionArea,
    id,
    cutter_height,
    enable_adaptive_head,
    mow_count,
    mow_head,
    name,
    obstacle_avoid_level,
    visual_ignore_obstacle_switch,
    x,
    y,
    mow_collect,
    mow_sweep,
    mow_shred
)

struct RidMowPatternParam {
    int mow_count;      // 割草次数
    int cutter_level;   // 刀盘转速
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RidMowPatternParam, mow_count, cutter_level)

// 骑线区域
struct RidArea
{
    int  id;            // 区域标识
    std::string name;   // 区域名称
    int cutter_height;  // 切割高度
    int mow_order;      // 割草顺序
    int ride_distance;  // 边界距离
    std::vector<std::array<int, 2>> vertexs;       // 坐标
    RidMowPatternParam mow_collect;     // 集草参数
    RidMowPatternParam mow_sweep;       // 集落叶参数
    RidMowPatternParam mow_shred;       // 碎草参数
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RidArea, id, name, cutter_height, mow_order, ride_distance, vertexs, mow_collect, mow_sweep, mow_shred)

struct MapRidAreaInfo
{
    std::string area_id;                  // 文件修改时间戳
    std::vector<RidArea> ridable_areas;     // 骑线区域
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MapRidAreaInfo, area_id, ridable_areas)

struct MapAreaInfo {
    std::string area_id;
    std::vector<ForbidArea> forbid_areas;          // 禁区
    std::vector<CustomArea> custom_areas;          // 自定义区域
    std::vector<RemoteForbidArea> remote_forbid_areas;  // 远程禁区
    std::vector<DumpArea> dump_grass_areas;             // 倒草区域
    std::vector<RegionArea> region_areas; // 自动划区信息
    std::vector<MapAreaJson::RidArea> ridable_areas; // 骑线区域
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MapAreaInfo, ridable_areas,area_id, forbid_areas, custom_areas, remote_forbid_areas, dump_grass_areas,region_areas)

/**
 * @brief 预约勿扰计划
 * 包含预约割草计划和勿扰割草计划
 */
struct PlanValue {
    int id;                     // id
    int start_time;             // 开始时间[秒]
    int end_time;               // 结束时间[秒]
    int active;                 // 是否启用 0:不启用 1:启用
    int repeat;                 // 重复模式
    int workmode;               // 工作模式 0:全局割草 1:区域割草
    int cutter_height;          // 切割高度[mm]
    int use_end_time;           // 使用结束时间 0:不使用 1:使用
    std::vector<int> week;      // 周几 1:周一 2:周二 3:周三 4:周四 5:周五 6:周六 7:周日
    std::vector<int> area_id;   // 区域ID
    std::vector<std::array<int, 2>> area_points;        // 分区坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(PlanValue, id, start_time, end_time, active, repeat, workmode, cutter_height, use_end_time, week, area_id, area_points)

struct MapPlanInfo {
    std::string plan_id;
    int timezone;                           // 时区 东八区:8 东九区:9
    int timezone_sec;                       // 时区秒数 对应的时区相对于0时区的秒数
    std::vector<PlanValue> appointment;     // 预约割草计划
    std::vector<PlanValue> no_disturb;      // 勿扰割草计划
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MapPlanInfo, plan_id, timezone, timezone_sec, appointment, no_disturb)

}