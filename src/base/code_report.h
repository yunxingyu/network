#pragma once

#include "event_bus.h"
#include "event_def.h"
#include <map>

const std::map<EV_ID, int> event_list {
    {EV_BT_CONNECTED,                           1000},      // 蓝牙配对成功
    {EV_BT_CONNECTING,                          1001},      // 蓝牙配对中
    {EV_BT_DISCONNECTED,                        1002},      // 蓝牙断开连接
    {EV_WIFI_CONFIG_SUCCESS,                    1003},      // 配网成功
    {EV_WIFI_STA_CONNECTED_SUCCESS,             1004},      // wifi已连接
    {EV_WIFI_STA_DISCONNECTED,                  1005},      // wifi已断开
    {EV_LORA_PAIR_SUCCESS,                      1006},      // LORA配对成功
    {EV_LORA_PAIR_FAIL,                         1007},      // LORA配对失败
    {EV_BUILD_MAP_DONE,                         1008},      // 地图创建成功
    {EV_ERROR_MAP_BUILD_FAIL,                   1009},      // 地图创建失败
    {EV_START_AUTO_BUILD_MAP_WARNNING,          1010},      // 开始自动建图
    {EV_START_REMOTE_CTRL_BUILD_MAP,            1011},      // 开始遥控建图
    {EV_APP_START_ACC_MAP,                      1012},      // 开始ACC建图
    {EV_POINT_MOW_START,                        1013},      // 开始定点切割
    {EV_MOW_FINISH,                             1014},      // 割草完成
    {EV_MOW_START,                              1015},      // 开始全局割草
    {EV_MOW_PAUSED,                             1016},      // 暂停割草
    {EV_MOW_RESUME,                             1017},      // 继续割草
    {EV_AREA_MOW_START,                         1018},      // 开始划区割草
    {EV_BACK_TO_CHARGER_START,                  1019},      // 开始回充
    {EV_BACK_TO_CHARGER_PAUSED,                 1016},      // 暂停回充
    {EV_SCHEDULE_MOW_START,                     1020},      // 开始预约全局割草
    {EV_LOW_BATTERY_FIND_CHARGER,               1021},      // 低点回充
    {EV_CHARGING,                               1022},      // 开始充电
    {EV_OTA_FIRMWARE_UPGRADING,                 1023},      // 升级中
    {EV_FACTORY_RESET_START,                    1024},      // 开始恢复出厂设置
    {EV_FIRMWARE_UPGRADE_DONE,                  1025},      // 升级完成
    {EV_OTA_FIRMWARE_START,                     1026},      // 开始升级
};

const std::map<EV_ID, int> error_list {
    {EV_RELOCATION_FAIL,                        2000},      // 定位失败
    {EV_ERROR_NO_MAP_START_GLOBAL_MOW,          2001},      // 地图异常，请在APP中查看解决方案
    {EV_FIRMWARE_UPGRADE_FAIL,                  2002},      // 固件升级失败
    {EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL,         2002},      // 固件下载失败
    {EV_START_FORM_FORBID_AREA,                 2003},      // 从禁区启动割草
    {EV_ERROR_NAVI_INTO_FORBID_AREA,            2003},      // 机器无法规划离开禁区
    {EV_ERROR_START_TASK_OUT_BOUNDARY_MAP,      2004},      // 设备已处于边界外，请将设备移动到工作区域内
    {EV_ERROR_RTK_HARDWARE,                     2005},      // RTK移动站硬件异常
    {EV_ERROR_RTK_COMM,                         2006},      // RTK通讯异常
    {EV_RTK_INIT_FAIL,                          2007},      // RTK初始化失败
    {EV_ERROR_COLLISION_STUCK,                  2008},      // 碰撞传感器卡住
    {EV_ERROR_IMU_DATA,                         2009},      // IMU数据异常
    {EV_ERROR_SENSOR_LIFT,                      2010},      // 抬起传感器异常
    {EV_ERROR_PHYSICAL_TURNOVER,                2010},      // 设备翻车
    {EV_LIFT_UP,                                2010},      // 工作中抱起设备或抱起状态下启动
    {EV_BACK_TO_CHARGER_FAIL,                   2011},      // 回充失败
    {EV_ERROR_PHYSICAL_TRAPPED,                 2012},      // 机器被困
    {EV_ERROR_CAN_NOT_DO_TASK_ON_SLOPE,         2013},      // 斜坡不能启动
    {EV_LOCALIZATION_ERROR,                     2014},      // 定位异常，请确保设备在信号覆盖范围内
    {EV_ERROR_PHYSICAL_OUT_OF_MAP,              2015},      // 设备越界，机器出工作区域
    {EV_ERROR_PHYSICAL_OUT_OF_SAFETY_FENCE,     2015},      // 设备越界，机器出安全栅栏
    {EV_ERROR_LMOTOR_OVERVOLTAGE,               2016},      // 左轮电机过压
    {EV_ERROR_LMOTOR_LACKVOLTAGE,               2016},      // 左轮电机欠压
    {EV_ERROR_LMOTOR_OVERCURRENT,               2016},      // 左轮电机过流
    {EV_ERROR_LMOTOR_STALL,                     2016},      // 左轮电机堵转
    {EV_ERROR_LMOTOR_PHASEOUT,                  2016},      // 左轮电机断相
    {EV_ERROR_LMOTOR_SHORTPHASE,                2016},      // 左轮电机短相
    {EV_ERROR_LMOTOR_OVERVLOAD,                 2016},      // 左轮电机过载
    {EV_ERROR_LMOTOR_BASEVOLTAGE,               2016},      // 左轮电机基准电压异常
    {EV_ERROR_LMOTOR_HALL,                      2016},      // 左轮电机霍尔异常
    {EV_ERROR_LMOTOR_TEMP,                      2016},      // 左轮电机温度异常
    {EV_ERROR_RMOTOR_OVERVOLTAGE,               2017},      // 右轮电机过压
    {EV_ERROR_RMOTOR_LACKVOLTAGE,               2017},      // 右轮电机欠压
    {EV_ERROR_RMOTOR_OVERCURRENT,               2017},      // 右轮电机过流
    {EV_ERROR_RMOTOR_STALL,                     2017},      // 右轮电机堵转
    {EV_ERROR_RMOTOR_PHASEOUT,                  2017},      // 右轮电机断相
    {EV_ERROR_RMOTOR_SHORTPHASE,                2017},      // 右轮电机短相
    {EV_ERROR_RMOTOR_OVERVLOAD,                 2017},      // 右轮电机过载
    {EV_ERROR_RMOTOR_BASEVOLTAGE,               2017},      // 右轮电机基准电压异常
    {EV_ERROR_RMOTOR_HALL,                      2017},      // 右轮电机霍尔异常
    {EV_ERROR_RMOTOR_TEMP,                      2017},      // 右轮电机温度异常
    {EV_ERROR_LIFT_MOTOR_STUCK,                 2018},      // 升降电机卡住
    {EV_ERROR_LIFT_MOTOR_STALL,                 2018},      // 升降电机电机堵转保护
    {EV_ERROR_LIFT_MOTOR_OVERCURRENT,           2018},      // 升降电机过流保护
    {EV_ERROR_KIT_LIFT_MOTOR_ERR,               2018},      // 升降电机开路或短路
    {EV_ERROR_CUT_MOTOR_STUCK,                  2019},      // 刀盘电机卡住
    {EV_ERROR_KIT_CUT_MOTOR_ERR,                2019},      // 刀盘电机开路或短路
    {EV_ERROR_CUT_MOTOR_INITIALIZATION,         2019},      // 刀盘电机初始化失败
    {EV_ERROR_CUT_MOTOR_OVERVOLTAGE,            2019},      // 刀盘电机过压保护
    {EV_ERROR_CUT_MOTOR_UNDERVOLTAGE,           2019},      // 刀盘电机欠压保护
    {EV_ERROR_CUT_MOTOR_OVERCURRENT,            2019},      // 刀盘电机过流保护
    {EV_ERROR_CUT_MOTOR_STALL,                  2019},      // 刀盘电机堵转保护
    {EV_ERROR_WIPERMO_OVERCURRENT,              2020},      // 雨刮器电机过流
    {EV_ERROR_WIPERMO_SHORTPHASE,               2021},      // 雨刮器电机短路
    {EV_ERROR_BATTERY_DISCONNECT,               2022},      // 充电中电池异常
    {EV_ERROR_BATTERY_OVERVOLTAGE,              2023},      // 电池过压保护
    {EV_ERROR_BATTERY_UNDERVOLTAGE,             2024},      // 电池欠压保护
    {EV_ERROR_BATTERY_OVERCURRENT,              2025},      // 电池过流
    {EV_ERROR_BATTERY_CHARGING,                 2026},      // 电池充电保护
    {EV_ERROR_BATTERY_OVERTEMP,                 2027},      // 电池温度过高
    {EV_ERROR_BATTERY_UNDERTEMP,                2028},      // 电池温度过低
};