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
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(CustomArea, id, name, cutter_height, mow_count, mow_mode, mow_order, mow_head, 
    enable_adaptive_head, obstacle_avoid_level, visual_ignore_obstacle_switch, vertexs)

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
    int  id;            // 区域标识
    std::string name;   // 区域名称
    std::vector<std::array<int, 2>> vertexs;       // 坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(DumpArea, remote, id, name, vertexs)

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
    y
)

// 骑线区域
struct RidArea
{
    int  id;            // 区域标识
    std::string name;   // 区域名称
    int cutter_height;  // 切割高度
    int mow_order;      // 割草顺序
    int ride_distance;  // 边界距离
    std::vector<std::array<int, 2>> vertexs;       // 坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RidArea, id, name, cutter_height, mow_order, ride_distance, vertexs)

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


}