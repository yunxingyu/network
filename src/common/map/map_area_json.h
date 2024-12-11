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
struct CustomArea
{   
    int  id;            // 禁区标识
    std::string name;   // 草地名称
    int cutter_height;   // 切割高度
    int mow_count;      // 割草次数
    int mow_mode;       // 割草模式
    int mow_order;      // 割草顺序
    std::vector<std::array<int, 2>> vertexs;       // 禁区坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(CustomArea, id, name, cutter_height, mow_count, mow_mode, mow_order, vertexs)

// 远程禁区
struct RemoteForbidArea
{
    int  id;            // 禁区标识
    std::vector<std::array<int, 2>> vertexs;       // 禁区坐标
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(RemoteForbidArea, id, vertexs)

struct MapAreaInfo
{
    std::string area_time;  
    std::vector<ForbidArea> forbid_areas;          // 禁区
    std::vector<CustomArea> custom_areas;          // 自定义区域
    std::vector<RemoteForbidArea> remote_forbid_areas;  // 远程禁区
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MapAreaInfo, area_time, forbid_areas, custom_areas, remote_forbid_areas)

}