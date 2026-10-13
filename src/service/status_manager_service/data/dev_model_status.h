#pragma once

/**
 * @file dev_model_status.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备任务、空闲等状态
 * @version 0.1
 * @date 2024-08-09
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include <cstdint>
#include "param_monitor.h"
#include "mower_def.h"
#include "date_time.h"
#include "path_util.h"
#include "data_common.h"

namespace DevModelStatus {

enum class EU_DevModel {
    IDLE    = MowStatus::MS_IDLE,       // 空闲
    PAUSE   = MowStatus::MS_PAUSE,      // 暂停
    CHARGE  = MowStatus::MS_CHARGING,   // 充电
    SLEEP   = MowStatus::MS_SLEEP,      // 休眠
    OTA     = MowStatus::MS_OTA,        // OTA
    POSITION        = MowStatus::MS_POSITION,    // 定位
    GLOBAL_MOWING   = MowStatus::MS_MOW,         // 全局割草
    ZONE_MOWING     = MowStatus::MS_MOW_ZONE,    // 区域割草
    POINT_MOWING    = MowStatus::MS_MOW_POINT,   // 定点割草
    MAPPING         = MowStatus::MS_BUILD_MAP,          // 建图
    BACK_TO_DOCK    = MowStatus::MS_BACK_TO_CHARGER,    // 回充
    RESUME_POINT    = MowStatus::MS_RESUME_TO_MOW_POINT,   // 返回断点
    SHUTDOWN        = MowStatus::MS_SHUTDOWN,       // 关机
    REMOTE_CTRL     = MowStatus::MS_REMOTE_CTRL,    // 远程控制
    FACTORY         = MowStatus::MS_FACTORY,        // 工厂模式
    DORMANT         = MowStatus::MS_DORMANT,        // 休眠模式
    CAMERA_CLEANING = MowStatus::MS_CAMERA_CLEAN,   // 相机清洁
    GOTO_TARGET     = MowStatus::MS_GO_TARGET_POINT, // 定点到达
    MOW_BORDER      = MowStatus::MS_MOW_BORDER,     // 骑线割草
    MOW_REGION      = MowStatus::MS_MOW_AUTO_ZONE,  // 区域割草
    MOW_NEST        = MowStatus::MS_MOW_CHARGER_REGION, // 充电区域割草
    MOW_DUMP_GRASS  = MowStatus::MS_MOW_DUMP_GRASS, // 倒草
    MS_CNT          = MowStatus::MS_CNT,             // 状态数量
};
NLOHMANN_JSON_SERIALIZE_ENUM(EU_DevModel, {
    {EU_DevModel::IDLE, "idle"},
    {EU_DevModel::PAUSE, "pause"},
    {EU_DevModel::CHARGE, "charge"},
    {EU_DevModel::SLEEP, "sleep"},
    {EU_DevModel::OTA, "ota"},
    {EU_DevModel::POSITION, "position"},
    {EU_DevModel::GLOBAL_MOWING, "globalmowing"},
    {EU_DevModel::ZONE_MOWING, "zonemowing"},
    {EU_DevModel::POINT_MOWING, "pointmowing"},
    {EU_DevModel::MAPPING, "mapping"},
    {EU_DevModel::BACK_TO_DOCK, "backtodock"},
    {EU_DevModel::RESUME_POINT, "resume_point"},
    {EU_DevModel::SHUTDOWN, "shutdown"},
    {EU_DevModel::REMOTE_CTRL, "remotectrl"},
    {EU_DevModel::FACTORY, "factory"},
    {EU_DevModel::DORMANT, "dormant"},
    {EU_DevModel::CAMERA_CLEANING, "camera_cleaning"},
    {EU_DevModel::GOTO_TARGET, "gototarget"},
    {EU_DevModel::MOW_BORDER, "bordermowing"},
    {EU_DevModel::MOW_REGION, "regionmowing"},
    {EU_DevModel::MOW_NEST, "nestmowing"},
    {EU_DevModel::MOW_DUMP_GRASS, "dumpgrass"},
    {EU_DevModel::MS_CNT, ""}
})

// 将 EU_DevModel 枚举转换为字符串
std::string modeToString(EU_DevModel mode);

/**
 * @brief OTA状态
 */
enum class EU_OtaState {
    NONE,               // 空闲
    DOWNLOADING,        // 下载中
    DOWNLOAD_SUCCESS,   // 下载成功
    DOWNLOAD_FAILED,    // 下载失败
    MD5_ERROR,          // 固件校验失败
    UPGRADING,          // 升级中
    FAILED,             // 升级失败
    SUCCESS             // 升级成功
};
NLOHMANN_JSON_SERIALIZE_ENUM(EU_OtaState, {
    {EU_OtaState::NONE, "none"},
    {EU_OtaState::DOWNLOADING, "downloading"},
    {EU_OtaState::DOWNLOAD_SUCCESS, "download_success"},
    {EU_OtaState::DOWNLOAD_FAILED, "download_failed"},
    {EU_OtaState::MD5_ERROR, "md5_error"},
    {EU_OtaState::UPGRADING, "upgrading"},
    {EU_OtaState::FAILED, "failed"},
    {EU_OtaState::SUCCESS, "success"}
})

struct OtaStatus {
    EU_OtaState states;
    int progress;
    int8_t error_code;
    
    // 添加比较操作符
    bool operator!=(const OtaStatus& other) const {
        return states != other.states || progress != other.progress || error_code != other.error_code;
    }
    
    bool operator==(const OtaStatus& other) const {
        return !(*this != other);
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(OtaStatus, states, progress,error_code)

/**
 * @brief 清扫面积
 */
struct MowingStatus {
    long long mowing_time;  // 累计时间 单位：秒
    long long mowing_area;  // 累计面积 单位：平方厘米

    bool operator==(const MowingStatus& other) const {
        return mowing_time == other.mowing_time && mowing_area == other.mowing_area;
    }

    bool operator!=(const MowingStatus& other) const {
        return mowing_time != other.mowing_time || mowing_area != other.mowing_area;
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowingStatus, mowing_time, mowing_area)

/**
 * @brief 建图状态
 */
enum EU_MappingStatus {
    IDLE,           // 无建图状态
    ACC_MAPPING,    // ACC建图
    CTRL_MAPPING,   // 遥控建图
    AREA_MAPPING,    // 禁区建图
    MAX_CNT
};
NLOHMANN_JSON_SERIALIZE_ENUM(EU_MappingStatus, {
    {EU_MappingStatus::IDLE, "idle"},
    {EU_MappingStatus::ACC_MAPPING, "acc_mapping"},
    {EU_MappingStatus::CTRL_MAPPING, "ctrl_mapping"},
    {EU_MappingStatus::AREA_MAPPING, "forbid_mapping"},
    {EU_MappingStatus::MAX_CNT, ""}
})

extern ParamMonitor<EU_DevModel> dev_model; // 设备模式
extern ParamMonitor<std::string> curpath;   //当前路径
extern ParamMonitor<std::string> mapping_path;   //当前路径
extern ParamMonitor<OtaStatus> ota_status;              // ota状态
extern ParamMonitor<MowingStatus> mowing_status;          // 割草数据

extern bool need_send_cur_path;  //是否需要发送当前路径

extern ParamMonitor<bool> ota_status_changed; // ota状态是否变化
extern int ota_upgrade_type; // ota升级类型 0-APP触发 1-静默升级
extern ParamMonitor<bool> mowing_status_changed; // 割草状态变化

extern ParamMonitor<bool> mow_remote_flag;  
extern int mow_remote_cutter_height;
extern int mow_remote_cutter_ctl;
extern int mow_remote_state;

extern ParamMonitor<nlohmann::json> remote_stream_state;  // 推流状态上报

extern std::mutex pathid_type_map_mutx;
extern std::map<uint64_t,int> pathid_type_map;

struct SubMowStatus {
    uint64_t path_id;
    int state;
    
    // 添加比较操作符
    bool operator!=(const SubMowStatus& other) const {
        return path_id != other.path_id || state != other.state;
    }
    
    bool operator==(const SubMowStatus& other) const {
        return !(*this != other);
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(SubMowStatus, path_id, state)

struct SubMowRemoteStatus {
    uint64_t path_id;
    int cutter_ctl;
    int state;
    int cutter_height;
    
    // 添加比较操作符
    bool operator!=(const SubMowRemoteStatus& other) const {
        return path_id != other.path_id || state != other.state || cutter_ctl != other.cutter_ctl || cutter_height != other.cutter_height;
    }
    
    bool operator==(const SubMowRemoteStatus& other) const {
        return !(*this != other);
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(SubMowRemoteStatus, path_id, cutter_ctl,state,cutter_height)

struct MowTask {
    SubMowStatus mow_full;
    SubMowStatus mow_zone;
    SubMowStatus mow_point;
    SubMowStatus mow_border;
    SubMowStatus mow_region;
    SubMowStatus mow_nest;
    SubMowRemoteStatus mow_remote;
    
    // 添加比较操作符
    bool operator!=(const MowTask& other) const {
        return mow_full != other.mow_full ||
               mow_zone != other.mow_zone ||
               mow_point != other.mow_point ||
               mow_border != other.mow_border ||
               mow_region != other.mow_region ||
               mow_nest != other.mow_nest ||
               mow_remote != other.mow_remote;
    }
    
    bool operator==(const MowTask& other) const {
        return !(*this != other);
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(MowTask, mow_full, mow_zone, mow_point, mow_border, mow_region, mow_nest,mow_remote)

extern ParamMonitor<MowTask> mow_task;
extern ParamMonitor<int> mow_task_changed;  // mow_task变化标志

/**
 * mow_task变化回调函数
 */
void on_mow_task_changed();

/**
 * 便捷的mow_task更新函数
 */
void update_mow_full_state(int state);
void update_mow_full_path_id(uint64_t path_id);
void update_mow_zone_state(int state);
void update_mow_zone_path_id(uint64_t path_id);
void update_mow_point_state(int state);
void update_mow_point_path_id(uint64_t path_id);
void update_mow_border_state(int state);
void update_mow_border_path_id(uint64_t path_id);
void update_mow_region_state(int state);
void update_mow_region_path_id(uint64_t path_id);
void update_mow_nest_state(int state);
void update_mow_nest_path_id(uint64_t path_id);
void update_mow_remote_state(int state);
void update_mow_remote_path_id(uint64_t path_id);


/**
 * OTA状态更新调用
 */
void change_ota_status();

// 便捷的ota_status更新函数
void update_ota_state(EU_OtaState state);
void update_ota_progress(int progress);
void update_ota_status(EU_OtaState state, int progress);
void update_ota_error_code(int8_t error_code);

/**
 * @brief 定点到达坐标
 * @param x 
 * @param y 
 */
struct Point {
    int x;
    int y;
    bool operator==(const Point& other) const {
        return x == other.x && y == other.y;
    }
    bool operator!=(const Point& other) const {
        return x != other.x || y != other.y;
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Point, x, y)
extern ParamMonitor<Point> point_xy;

void update_point_xy(int x, int y);

extern ParamMonitor<std::string> active_area;       // 划区割草区域
extern ParamMonitor<std::string> region_area;       // 分区割草区域

extern int elec;                        // (0-100)剩余电量%
extern ParamMonitor<int> err_code;      // 错误码
extern ParamMonitor<int> event_code;    // 事件码
extern ParamMonitor<bool> event_code_change;    // 事件码变化标志
extern ParamMonitor<bool> err_code_change;      // 错误码变化标志
extern ModAntiLossPose anti_loss_pose;  // 防丢位置信息
void change_anti_loss_pose();

extern ParamMonitor<std::string> url_prefix_current;

/**
 * @brief 参数初始化
 */
void on_init();

/**
 * @brief 获取所有状态
 * @param root_json 
 */
void get_all_status(nlohmann::json& root_json);

/**
 * @brief 获取变化状态
 * @param root_json 
 */
void get_changed_status(nlohmann::json& root_json);

void get_pose(nlohmann::json& root_json);

void clean_mowing_status();

void get_acc_status(nlohmann::json& root_json, bool focus);

}