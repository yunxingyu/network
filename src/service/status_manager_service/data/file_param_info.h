#pragma once

/**
 * @file file_param_info.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备文件相关参数
 * @version 0.1
 * @date 2024-09-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include "param_monitor.h"

namespace FileParamInfo
{

struct HasMap {
    int value;
    int time;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(HasMap, value, time)

extern ParamMonitor<std::string> map_tar_time;      //时间戳：app根据时间戳从S3拉取地图
extern ParamMonitor<std::string> path_time;     //时间戳：app根据时间戳从S3拉取历史路径
extern ParamMonitor<std::string> area_time;     //时间戳：app根据时间戳从S3拉取禁区信息
extern ParamMonitor<std::string> ridable_area_time; // 骑线区域文件更新时间戳

extern bool is_mapping;     //是否正在建图

extern ParamMonitor<std::string> cur_used_map_id;     //当前使用的地图id
extern ParamMonitor<std::string> has_uploaded_map_id; //已经上传的地图id

extern uint64_t path_id;     //当前路径id
extern ParamMonitor<std::string> cur_used_path_id;    //当前使用的建图路径id
extern ParamMonitor<std::string> has_uploaded_path_id; //已经上传的建图路径id

extern ParamMonitor<std::string> cur_used_area_id;        //当前使用的禁区id
extern ParamMonitor<std::string> has_uploaded_area_id;    //经上传的禁区id

extern ParamMonitor<std::string> cur_used_rid_area_id;      // 骑线文件
extern ParamMonitor<std::string> has_uploaded_rid_area_id;

extern ParamMonitor<int> has_map_changed;
extern HasMap has_map;           // 是否有图

extern bool need_upload_area;
extern bool need_upload_rid_area;

extern uint32_t map_area; // 地图大小    

void on_init();

void get_all_status(nlohmann::json& root_json);

void get_changed_status(nlohmann::json& root_json);

void get_map_area();

}