#pragma once

/**
 * @file file_param_info.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备文件相关参数
 * @version 0.2
 * @date 2024-09-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include "param_monitor.h"
#include <cstdint>

namespace FileParamInfo
{

// 文件类型位掩码定义 (只支持地图和区域文件)
#define MAP_FILE_BIT           (1 << 0)  // 地图文件标识符，占用 bit 0-1
#define AREA_FILE_BIT          (1 << 1)  // 区域文件标识符，占用 bit 2-3
#define PLAN_FILE_BIT          (1 << 2)  // 预约文件标识符，占用 bit 4-5

// 上传状态定义 (每个文件占用2位)
#define UPLOAD_NOT_NEEDED      0         // 本地无对应文件
#define UPLOAD_IN_PROGRESS     1         // 本地有对应文件，正在上传
#define UPLOAD_SUCCESS         2         // 本地有对应文件，上传成功
#define UPLOAD_FAILED          3         // 本地有对应文件，上传失败

// 完整状态掩码 (所有文件都上传成功)
#define ALL_FILES_SUCCESS      ((UPLOAD_SUCCESS << 0) | (UPLOAD_SUCCESS << 2) | (UPLOAD_SUCCESS << 4))

extern ParamMonitor<std::string> cur_used_map_id;     //当前使用的地图id
extern ParamMonitor<std::string> has_uploaded_map_id; //已经上传的地图id

extern ParamMonitor<std::string> cur_used_path_id;    //当前使用的建图路径id
extern ParamMonitor<std::string> has_uploaded_path_id; //已经上传的建图路径id

extern ParamMonitor<std::string> cur_used_area_id;        //当前使用的区域id
extern ParamMonitor<std::string> has_uploaded_area_id;    //已经上传的区域id

extern ParamMonitor<std::string> cur_used_plan_id;     // 当前使用的预约割草计划id,每次修改时更新
extern ParamMonitor<std::string> has_uploaded_plan_id; // 已经上传的预约割草计划id,每次上传成功时更新

extern uint32_t map_area; // 地图大小    

extern ParamMonitor<int> map_state;             // 地图文件上传状态
extern ParamMonitor<int> sub_map_state;         // 子地图文件上传状态
extern ParamMonitor<int> sub_area_state;        // 子区域文件上传状态
extern ParamMonitor<int> sub_plan_state;        // 子预约勿扰计划文件上传状态
extern ParamMonitor<bool> map_status_changed;   // 地图状态变化标志
extern ParamMonitor<bool> need_upload_data_point; // 是否需要上传数据点标志

extern ParamMonitor<uint64_t> rtk_id;           // RTK文件ID
extern ParamMonitor<int> rtk_state;             // RTK文件上传状态

/**
 * @brief 历史路径信息
 * 
 */
struct HistoryPathInfo {
    uint64_t path_id;
    std::string map_id;

    HistoryPathInfo() : path_id(0), map_id("") {}

    bool operator!=(const HistoryPathInfo& other) const {
        return path_id != other.path_id || map_id != other.map_id;
    }
    
    bool operator==(const HistoryPathInfo& other) const {
        return !(*this != other);
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(HistoryPathInfo, path_id, map_id)

extern ParamMonitor<HistoryPathInfo> history_path_info;
extern ParamMonitor<int> history_path_info_changed;

// 位操作辅助函数
/**
 * @brief 根据文件类型计算位位置
 * 
 * @param file_type_bit 
 * @return int 
 */
int get_file_bit_position(int file_type_bit);
/**
 * @brief 设置文件上传状态
 * 
 * @param file_type_bit 
 * @param state 
 */
void set_file_upload_state(int file_type_bit, int state);
/**
 * @brief 获取文件上传状态
 * 
 * @param file_type_bit 
 * @return int 
 */
int get_file_upload_state(int file_type_bit);
/**
 * @brief 检查文件是否正在上传
 * 
 * @param file_type_bit 
 * @return true 
 * @return false 
 */
bool is_file_uploading(int file_type_bit);
/**
 * @brief 检查文件是否上传成功
 * 
 * @param file_type_bit 
 * @return true 
 * @return false 
 */
bool is_file_upload_success(int file_type_bit);

void on_init();

void get_all_status(nlohmann::json& root_json);

void get_changed_status(nlohmann::json& root_json);

void get_map_area();

/**
 * history_path_info变化回调函数
 */
void on_history_path_info_changed();

}