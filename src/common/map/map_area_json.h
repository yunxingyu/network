#pragma once

#include <vector>
#include <nlohmann/json.hpp>

namespace MapAreaJson {

// 禁区
struct ForbidArea {
    int id = 0;                                 // 禁区标识
    std::vector<std::array<int, 2>> vertexs;    // 禁区坐标
};

inline void to_json(nlohmann::json& j, const ForbidArea& a) {
    j = nlohmann::json{{"id", a.id}, {"vertexs", a.vertexs}};
}
inline void from_json(const nlohmann::json& j, ForbidArea& a) {
    if (j.contains("id")) j.at("id").get_to(a.id);
    if (j.contains("vertexs")) j.at("vertexs").get_to(a.vertexs);
}

// 工作模式独立参数,针对不同区域的集草、集碎草、集落叶三种模式
struct MowPatternParam {
    int mow_count = 0;      // 割草次数
    int cutter_level = 0;   // 刀盘转速
    int mow_speed = 0;      // 行走速度
    int path_space = 0;     // 弓子间距
    bool is_set = false;    // true: JSON中显式存在该字段（无论值是否为0）
};

inline bool IsMowPatternParamEmpty(const MowPatternParam& p) {
    return !p.is_set;  // 没解析过 = 空
}

inline void to_json(nlohmann::json& j, const MowPatternParam& p) {
    j = nlohmann::json{
        {"mow_count", p.mow_count},
        {"cutter_level", p.cutter_level},
        {"mow_speed", p.mow_speed},
        {"path_space", p.path_space}
    };
}

inline void from_json(const nlohmann::json& j, MowPatternParam& p) {
    p.is_set = false;
    if (j.contains("mow_count"))   { j.at("mow_count").get_to(p.mow_count);     p.is_set = true; }
    if (j.contains("cutter_level")) { j.at("cutter_level").get_to(p.cutter_level); p.is_set = true; }
    if (j.contains("mow_speed"))   { j.at("mow_speed").get_to(p.mow_speed);     p.is_set = true; }
    if (j.contains("path_space"))  { j.at("path_space").get_to(p.path_space);    p.is_set = true; }
}

struct RestoreDefaultParam {
    int id = 0;
    int restore_default = 0;
};

inline void to_json(nlohmann::json& j, const RestoreDefaultParam& p) {
    j = nlohmann::json{{"id", p.id}, {"restore_default", p.restore_default}};
}
inline void from_json(const nlohmann::json& j, RestoreDefaultParam& p) {
    if (j.contains("id")) j.at("id").get_to(p.id);
    if (j.contains("restore_default")) j.at("restore_default").get_to(p.restore_default);
}

// 自定义区域
struct CustomArea {
    int id = 0;                         // 禁区标识
    std::string name;                   // 草地名称
    int cutter_height = 0;              // 切割高度
    int mow_count = 0;                  // 割草次数
    int mow_mode = 0;                   // 割草模式
    int mow_order = 0;                  // 割草顺序
    int mow_head = 0;                   // 割草方向
    int enable_adaptive_head = 0;       // 自适应角度开关
    int obstacle_avoid_level = 0;       // 感知障碍物等级
    int visual_ignore_obstacle_switch = 0;  // 感知障碍物开关
    std::vector<std::array<int, 2>> vertexs;    // 区域坐标
    MowPatternParam mow_collect;        // 集草参数
    MowPatternParam mow_sweep;          // 集落叶参数
    MowPatternParam mow_shred;          // 碎草参数
};

inline void to_json(nlohmann::json& j, const CustomArea& a) {
    j = nlohmann::json{
        {"id", a.id},
        {"name", a.name},
        {"cutter_height", a.cutter_height},
        {"mow_count", a.mow_count},
        {"mow_mode", a.mow_mode},
        {"mow_order", a.mow_order},
        {"mow_head", a.mow_head},
        {"enable_adaptive_head", a.enable_adaptive_head},
        {"obstacle_avoid_level", a.obstacle_avoid_level},
        {"visual_ignore_obstacle_switch", a.visual_ignore_obstacle_switch},
        {"vertexs", a.vertexs}
    };
    // 只有JSON中显式存在过，才输出（包括全0的情况）
    if (a.mow_collect.is_set) j["mow_collect"] = a.mow_collect;
    if (a.mow_sweep.is_set)   j["mow_sweep"] = a.mow_sweep;
    if (a.mow_shred.is_set)   j["mow_shred"] = a.mow_shred;
}

inline void from_json(const nlohmann::json& j, CustomArea& a) {
    if (j.contains("id")) j.at("id").get_to(a.id);
    if (j.contains("name")) j.at("name").get_to(a.name);
    if (j.contains("cutter_height")) j.at("cutter_height").get_to(a.cutter_height);
    if (j.contains("mow_count")) j.at("mow_count").get_to(a.mow_count);
    if (j.contains("mow_mode")) j.at("mow_mode").get_to(a.mow_mode);
    if (j.contains("mow_order")) j.at("mow_order").get_to(a.mow_order);
    if (j.contains("mow_head")) j.at("mow_head").get_to(a.mow_head);
    if (j.contains("enable_adaptive_head")) j.at("enable_adaptive_head").get_to(a.enable_adaptive_head);
    if (j.contains("obstacle_avoid_level")) j.at("obstacle_avoid_level").get_to(a.obstacle_avoid_level);
    if (j.contains("visual_ignore_obstacle_switch")) j.at("visual_ignore_obstacle_switch").get_to(a.visual_ignore_obstacle_switch);
    if (j.contains("vertexs")) j.at("vertexs").get_to(a.vertexs);
    if (j.contains("mow_collect")) j.at("mow_collect").get_to(a.mow_collect);
    if (j.contains("mow_sweep")) j.at("mow_sweep").get_to(a.mow_sweep);
    if (j.contains("mow_shred")) j.at("mow_shred").get_to(a.mow_shred);
}

// 远程禁区
struct RemoteForbidArea {
    int id = 0;                                 // 禁区标识
    std::vector<std::array<int, 2>> vertexs;    // 禁区坐标
};

inline void to_json(nlohmann::json& j, const RemoteForbidArea& a) {
    j = nlohmann::json{{"id", a.id}, {"vertexs", a.vertexs}};
}
inline void from_json(const nlohmann::json& j, RemoteForbidArea& a) {
    if (j.contains("id")) j.at("id").get_to(a.id);
    if (j.contains("vertexs")) j.at("vertexs").get_to(a.vertexs);
}

// 倒草区域
struct DumpArea {
    bool remote = false;    // 是否遥控创建的倒草区域
    int eid = 0;            // 倒草区电子桥id值
    int id = 0;             // 区域标识
    std::string name;       // 区域名称
    std::vector<std::array<int, 2>> vertexs;    // 坐标
    bool disable = false; // 标识倒草区是否失效
};

inline void to_json(nlohmann::json& j, const DumpArea& a) {
    j = nlohmann::json{
        {"remote", a.remote},
        {"eid", a.eid},
        {"id", a.id},
        {"name", a.name},
        {"vertexs", a.vertexs},
        {"disable", a.disable}
    };
}
inline void from_json(const nlohmann::json& j, DumpArea& a) {
    if (j.contains("remote")) j.at("remote").get_to(a.remote);
    if (j.contains("eid")) j.at("eid").get_to(a.eid);
    if (j.contains("id")) j.at("id").get_to(a.id);
    if (j.contains("name")) j.at("name").get_to(a.name);
    if (j.contains("vertexs")) j.at("vertexs").get_to(a.vertexs);
    if (j.contains("disable")) j.at("disable").get_to(a.disable);
}

struct RegionArea {
    int id = 0;
    int cutter_height = 0;
    int enable_adaptive_head = 0;
    int mow_count = 0;
    int mow_head = 0;
    std::string name = "";
    int obstacle_avoid_level = 0;
    int visual_ignore_obstacle_switch = 0;
    int x = 0;
    int y = 0;
    MowPatternParam mow_collect;        // 集草参数
    MowPatternParam mow_sweep;          // 集落叶参数
    MowPatternParam mow_shred;          // 碎草参数
};

inline void to_json(nlohmann::json& j, const RegionArea& a) {
    j = nlohmann::json{
        {"id", a.id},
        {"cutter_height", a.cutter_height},
        {"enable_adaptive_head", a.enable_adaptive_head},
        {"mow_count", a.mow_count},
        {"mow_head", a.mow_head},
        {"name", a.name},
        {"obstacle_avoid_level", a.obstacle_avoid_level},
        {"visual_ignore_obstacle_switch", a.visual_ignore_obstacle_switch},
        {"x", a.x},
        {"y", a.y}
    };
    if (a.mow_collect.is_set) j["mow_collect"] = a.mow_collect;
    if (a.mow_sweep.is_set)   j["mow_sweep"] = a.mow_sweep;
    if (a.mow_shred.is_set)   j["mow_shred"] = a.mow_shred;
}

inline void from_json(const nlohmann::json& j, RegionArea& a) {
    if (j.contains("id")) j.at("id").get_to(a.id);
    if (j.contains("cutter_height")) j.at("cutter_height").get_to(a.cutter_height);
    if (j.contains("enable_adaptive_head")) j.at("enable_adaptive_head").get_to(a.enable_adaptive_head);
    if (j.contains("mow_count")) j.at("mow_count").get_to(a.mow_count);
    if (j.contains("mow_head")) j.at("mow_head").get_to(a.mow_head);
    if (j.contains("name")) j.at("name").get_to(a.name);
    if (j.contains("obstacle_avoid_level")) j.at("obstacle_avoid_level").get_to(a.obstacle_avoid_level);
    if (j.contains("visual_ignore_obstacle_switch")) j.at("visual_ignore_obstacle_switch").get_to(a.visual_ignore_obstacle_switch);
    if (j.contains("x")) j.at("x").get_to(a.x);
    if (j.contains("y")) j.at("y").get_to(a.y);
    if (j.contains("mow_collect")) j.at("mow_collect").get_to(a.mow_collect);
    if (j.contains("mow_sweep")) j.at("mow_sweep").get_to(a.mow_sweep);
    if (j.contains("mow_shred")) j.at("mow_shred").get_to(a.mow_shred);
}

struct RidMowPatternParam {
    int mow_count = 0;      // 割草次数
    int cutter_level = 0;   // 刀盘转速
    bool is_set = false;
};

inline bool IsRidMowPatternParamEmpty(const RidMowPatternParam& p) {
    return !p.is_set;
}

inline void to_json(nlohmann::json& j, const RidMowPatternParam& p) {
    j = nlohmann::json{{"mow_count", p.mow_count}, {"cutter_level", p.cutter_level}};
}

inline void from_json(const nlohmann::json& j, RidMowPatternParam& p) {
    p.is_set = false;
    if (j.contains("mow_count"))   { j.at("mow_count").get_to(p.mow_count);   p.is_set = true; }
    if (j.contains("cutter_level")) { j.at("cutter_level").get_to(p.cutter_level); p.is_set = true; }
}

// 骑线区域
struct RidArea {
    int id = 0;             // 区域标识
    std::string name;       // 区域名称
    int cutter_height = 0;  // 切割高度
    int mow_order = 0;      // 割草顺序
    int ride_distance = 0;  // 边界距离
    std::vector<std::array<int, 2>> vertexs;    // 坐标
    RidMowPatternParam mow_collect;   // 集草参数
    RidMowPatternParam mow_sweep;     // 集落叶参数
    RidMowPatternParam mow_shred;     // 碎草参数
};

inline void to_json(nlohmann::json& j, const RidArea& a) {
    j = nlohmann::json{
        {"id", a.id},
        {"name", a.name},
        {"cutter_height", a.cutter_height},
        {"mow_order", a.mow_order},
        {"ride_distance", a.ride_distance},
        {"vertexs", a.vertexs}
    };
    if (a.mow_collect.is_set) j["mow_collect"] = a.mow_collect;
    if (a.mow_sweep.is_set)   j["mow_sweep"] = a.mow_sweep;
    if (a.mow_shred.is_set)   j["mow_shred"] = a.mow_shred;
}

inline void from_json(const nlohmann::json& j, RidArea& a) {
    if (j.contains("id")) j.at("id").get_to(a.id);
    if (j.contains("name")) j.at("name").get_to(a.name);
    if (j.contains("cutter_height")) j.at("cutter_height").get_to(a.cutter_height);
    if (j.contains("mow_order")) j.at("mow_order").get_to(a.mow_order);
    if (j.contains("ride_distance")) j.at("ride_distance").get_to(a.ride_distance);
    if (j.contains("vertexs")) j.at("vertexs").get_to(a.vertexs);
    if (j.contains("mow_collect")) j.at("mow_collect").get_to(a.mow_collect);
    if (j.contains("mow_sweep")) j.at("mow_sweep").get_to(a.mow_sweep);
    if (j.contains("mow_shred")) j.at("mow_shred").get_to(a.mow_shred);
}

struct MapRidAreaInfo {
    std::string area_id;                    // 文件修改时间戳
    std::vector<RidArea> ridable_areas;     // 骑线区域
};

inline void to_json(nlohmann::json& j, const MapRidAreaInfo& m) {
    j = nlohmann::json{{"area_id", m.area_id}, {"ridable_areas", m.ridable_areas}};
}
inline void from_json(const nlohmann::json& j, MapRidAreaInfo& m) {
    if (j.contains("area_id")) j.at("area_id").get_to(m.area_id);
    if (j.contains("ridable_areas")) j.at("ridable_areas").get_to(m.ridable_areas);
}

// 子结构：割草收集/粉碎/清扫参数
struct MowSubParam {
    int cutter_level;
    int mow_count;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowSubParam, cutter_level, mow_count)

// 打边参数结构
struct EdgeCuttingArea {
    int id;
    std::string name;
    int cutter_height;
    int cutting_distance;
    int mow_order;
    MowSubParam mow_collect;
    MowSubParam mow_shred;
    MowSubParam mow_sweep;
    std::vector<std::array<int, 2>> vertexs;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(EdgeCuttingArea, id, name, cutter_height, cutting_distance, mow_order,
                                                mow_collect, mow_shred, mow_sweep, vertexs)

struct MapAreaInfo {
    std::string area_id;
    std::vector<ForbidArea> forbid_areas;           // 禁区
    std::vector<CustomArea> custom_areas;           // 自定义区域
    std::vector<RemoteForbidArea> remote_forbid_areas;  // 远程禁区
    std::vector<DumpArea> dump_grass_areas;             // 倒草区域
    std::vector<RegionArea> region_areas; // 自动划区信息
    std::vector<MapAreaJson::RidArea> ridable_areas; // 骑线区域
    std::vector<EdgeCuttingArea> edge_cutting_areas; // 打边区域
};

inline void to_json(nlohmann::json& j, const MapAreaInfo& m) {
    j = nlohmann::json{
        {"area_id", m.area_id},
        {"forbid_areas", m.forbid_areas},
        {"remote_forbid_areas", m.remote_forbid_areas},
        {"dump_grass_areas", m.dump_grass_areas}
    };
    if (!m.custom_areas.empty())   j["custom_areas"] = m.custom_areas;
    if (!m.region_areas.empty())   j["region_areas"] = m.region_areas;
    if (!m.ridable_areas.empty())  j["ridable_areas"] = m.ridable_areas;
    if (!m.edge_cutting_areas.empty())  j["edge_cutting_areas"] = m.edge_cutting_areas;
}

inline void from_json(const nlohmann::json& j, MapAreaInfo& m) {
    if (j.contains("area_id")) j.at("area_id").get_to(m.area_id);
    if (j.contains("forbid_areas")) j.at("forbid_areas").get_to(m.forbid_areas);
    if (j.contains("custom_areas")) j.at("custom_areas").get_to(m.custom_areas);
    if (j.contains("remote_forbid_areas")) j.at("remote_forbid_areas").get_to(m.remote_forbid_areas);
    if (j.contains("dump_grass_areas")) j.at("dump_grass_areas").get_to(m.dump_grass_areas);
    if (j.contains("region_areas")) j.at("region_areas").get_to(m.region_areas);
    if (j.contains("ridable_areas")) j.at("ridable_areas").get_to(m.ridable_areas);
    if (j.contains("edge_cutting_areas")) j.at("edge_cutting_areas").get_to(m.edge_cutting_areas);
}

/**
 * @brief 预约勿扰计划
 * 包含预约割草计划和勿扰割草计划
 */
struct PlanValue {
    int id = 0;                     // id
    int start_time = 0;             // 开始时间[秒]
    int end_time = 0;               // 结束时间[秒]
    int active = 0;                 // 是否启用 0:不启用 1:启用
    int repeat = 0;                 // 重复模式
    int workmode = 0;               // 工作模式 0:全局割草 1:区域割草
    int cutter_height = 0;          // 切割高度[mm]
    int use_end_time = 0;           // 使用结束时间 0:不使用 1:使用
    std::vector<int> week;          // 周几 1:周一 2:周二 3:周三 4:周四 5:周五 6:周六 7:周日
    std::vector<int> area_id;       // 区域ID
    std::vector<std::array<int, 2>> area_points;    // 分区坐标
};

inline void to_json(nlohmann::json& j, const PlanValue& p) {
    j = nlohmann::json{
        {"id", p.id},
        {"start_time", p.start_time},
        {"end_time", p.end_time},
        {"active", p.active},
        {"repeat", p.repeat},
        {"workmode", p.workmode},
        {"cutter_height", p.cutter_height},
        {"use_end_time", p.use_end_time},
        {"week", p.week},
        {"area_id", p.area_id},
        {"area_points", p.area_points}
    };
}
inline void from_json(const nlohmann::json& j, PlanValue& p) {
    if (j.contains("id")) j.at("id").get_to(p.id);
    if (j.contains("start_time")) j.at("start_time").get_to(p.start_time);
    if (j.contains("end_time")) j.at("end_time").get_to(p.end_time);
    if (j.contains("active")) j.at("active").get_to(p.active);
    if (j.contains("repeat")) j.at("repeat").get_to(p.repeat);
    if (j.contains("workmode")) j.at("workmode").get_to(p.workmode);
    if (j.contains("cutter_height")) j.at("cutter_height").get_to(p.cutter_height);
    if (j.contains("use_end_time")) j.at("use_end_time").get_to(p.use_end_time);
    if (j.contains("week")) j.at("week").get_to(p.week);
    if (j.contains("area_id")) j.at("area_id").get_to(p.area_id);
    if (j.contains("area_points")) j.at("area_points").get_to(p.area_points);
}

struct MapPlanInfo {
    std::string plan_id;
    int timezone = 0;                           // 时区 东八区:8 东九区:9
    int timezone_sec = 0;                       // 时区秒数 对应的时区相对于0时区的秒数
    std::vector<PlanValue> appointment;     // 预约割草计划
    std::vector<PlanValue> no_disturb;      // 勿扰割草计划
};

inline void to_json(nlohmann::json& j, const MapPlanInfo& m) {
    j = nlohmann::json{
        {"plan_id", m.plan_id},
        {"timezone", m.timezone},
        {"timezone_sec", m.timezone_sec},
        {"appointment", m.appointment},
        {"no_disturb", m.no_disturb}
    };
}
inline void from_json(const nlohmann::json& j, MapPlanInfo& m) {
    if (j.contains("plan_id")) j.at("plan_id").get_to(m.plan_id);
    if (j.contains("timezone")) j.at("timezone").get_to(m.timezone);
    if (j.contains("timezone_sec")) j.at("timezone_sec").get_to(m.timezone_sec);
    if (j.contains("appointment")) j.at("appointment").get_to(m.appointment);
    if (j.contains("no_disturb")) j.at("no_disturb").get_to(m.no_disturb);
}

} // namespace MapAreaJson
