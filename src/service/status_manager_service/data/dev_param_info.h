#pragma once

/**
 * @file dev_param_info.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备参数信息
 * @version 0.2
 * @date 2024-08-09
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include "param_monitor.h"
#include "data_common.h"

namespace DevParamInfo{

// 版本信息
struct FwVersion {
    std::string system_version;         // 系统版本
    std::string image_version;          // 镜像版本
    std::string main_board;             // 主板版本
    std::string exten_board;            // 扩展板版本
    std::string rtk_base;               // RTK基站版本
    std::string rtk_base_module;        // RTK基站模块版本
    std::string rtk_mobile;             // RTK移动站版本
    std::string charge_board;           // 充电板版本
    std::string ui_board;               // UI板版本
    std::string cutter_board;           // 割草板版本
    std::string collector_board;        // 集草框板版本
    std::string lidar_board;            // 激光雷达板版本
    std::string wheel_left_board;       // 左轮电机驱动板版本
    std::string wheel_right_board;      // 右轮电机驱动板版本
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(FwVersion, system_version, image_version, 
    main_board, exten_board, rtk_base, rtk_base_module, rtk_mobile, charge_board, ui_board, cutter_board, collector_board, lidar_board,wheel_left_board,wheel_right_board)

extern FwVersion fw_version;                        // 固件版本
extern ParamMonitor<int> dev_pin;                   // 设备pin码
extern ParamMonitor<int> mow_count;                 // 全局割草次数
extern ParamMonitor<int> mow_mode;                  // 全局割草模式
extern ParamMonitor<int> cutter_height;             // 全局割草高度
extern ParamMonitor<int> mow_head;                  // 全局割草角度
extern ParamMonitor<int> rid_switch;                // 全局割草骑线开关
extern ParamMonitor<int> pobctl_switch;             // 全局割草避障开关
extern ParamMonitor<int> pobctl_level;              // 全局割草避障等级
extern ParamMonitor<int> volume;                    // 音量
extern ParamMonitor<int> camera_switch;             // 相机异常继续干开关
extern ParamMonitor<int> child_lock_switch;         // 儿童锁开关
extern ParamMonitor<int> work_mode;                 // 工作模式
extern ParamMonitor<int> music_package;             // 语音包语言
extern ParamMonitor<int> rain_continue_time;        // 断点续割时间
extern ParamMonitor<int> log_switch;                // 日志上传
extern ParamMonitor<int> indoor_switch;             // 室内模式
extern ParamMonitor<int> anti_loss_switch;          // 防丢模式
extern ParamMonitor<int> anti_loss_radius;          // 防丢半径
extern ParamMonitor<int> rain_switch;               // 雨水检测
extern ParamMonitor<int> enable_adaptive_head;      // 自适应角度开关
extern ParamMonitor<int> nest_switch;               // 窝点割草开关
extern ParamMonitor<int> nest_mow_count;            // 窝边割草次数
extern ParamMonitor<int> nest_cutter_height;        // 窝边割草高度
extern ParamMonitor<int> nest_pobctl_switch;        // 窝边割草避障开关
extern ParamMonitor<int> nest_pobctl_level;         // 窝边割草避障等级
extern ParamMonitor<int> nest_cutter_level;         // 窝边割草刀盘挡位
extern ParamMonitor<int> ui_lock_key;               // 钥匙开关(ModCanLockKeyFb.lock_key, 1:钥匙缺失)
extern ParamMonitor<int> rtk_base_state;            // RTK基站选择
extern ParamMonitor<int> nrtk_base_sdk;             // NRTK基站厂商选择
extern ParamMonitor<int> grass_bag_in_position;     // 集草框在位标志位
extern ParamMonitor<int> grass_shield_in_position;  // 挡草板在位标志位
extern ParamMonitor<int> edge_cut_status;           // 打边摆臂状态 1:展开 2:收回 0:异常
extern ParamMonitor<int> grass_collect_mow_count;       // 集草模式割草次数
extern ParamMonitor<int> grass_collect_cutter_level;    // 集草模式刀盘转速
extern ParamMonitor<int> grass_collect_mow_speed;       // 集草模式行走速度
extern ParamMonitor<int> grass_collect_path_space;      // 集草模式弓子间距
extern ParamMonitor<int> leaf_collect_mow_count;        // 集落叶模式割草次数
extern ParamMonitor<int> leaf_collect_cutter_level;     // 集落叶模式刀盘转速
extern ParamMonitor<int> leaf_collect_mow_speed;        // 集落叶模式行走速度
extern ParamMonitor<int> leaf_collect_path_space;       // 集落叶模式弓子间距
extern ParamMonitor<int> fragment_collect_mow_count;    // 集碎草模式割草次数
extern ParamMonitor<int> fragment_collect_cutter_level; // 集碎草模式刀盘转速
extern ParamMonitor<int> fragment_collect_mow_speed;    // 集碎草模式行走速度
extern ParamMonitor<int> fragment_collect_path_space;   // 集碎草模式弓子间距
extern ParamMonitor<int> light_switch;              // 补光灯开关

extern ParamMonitor<bool> music_cfg_change; 
extern ParamMonitor<std::string> voice_status ;// 语音下载状态 
extern ParamMonitor<std::string> download_music_name ;// 下载语音包的名字
extern ParamMonitor<int> voice_progress; //    语音包下载进度 

extern ParamMonitor<long long> start_factory_reset_ts_sec; // 开始恢复出厂设置的时间戳 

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

}