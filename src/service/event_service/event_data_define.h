#pragma once

#include "event_def.h"
#include "event_bus.h"

#include <map>
#include <set>

/**
 * @brief IOT需要处理事件
 */
const int16_t iot_events_list[] = {
    EV_GPS_CONNECTED,               // GPS 连接成功
    EV_GPS_DISCONNECTED,            // GPS 断开连接
    EV_MS_UPDATA,                   // mow_model 状态更新
    EV_CAN_NOT_DO_TIME_WORK_IN_SLIENT_MODE,    // 勿扰模式不能执行预约
    EV_SET_TIMETACTICS_DONE,
    EV_SET_TIMETACTICS_CHANGE,      // 定时任务更新
    EV_UI_START,                    // UI 启动
    EV_UI_CUTTER_DONE,              // UI 刀盘高度调整
    EV_FACTORY_RESET_START,         // 工厂重置
    EV_ANTI_LOSS_POSE_UPDATE,       // 位置反丢失更新
    EV_MOW_START,                   // 任务开始
    EV_CLEAN_NAVIMAP_DONE,          // 导航地图清理完成
    EV_CHARGER_LOCATION,            //在充电桩上摆好位姿

    EV_START_RECORD_REMOTE_FORBID_PATH ,    // 开始远程遥控禁止区域
    EV_RECORD_REMOTE_FORBID_PATH_DONE,      // 远程遥控禁止区域完成
    EV_RECORD_REMOTE_FORBID_PATH_FAIL,      // 远程遥控禁止区域失败
    EV_START_RECORD_REMOTE_CONTROL_PATH,    // 开始远程遥控路径
    EV_RECORD_REMOTE_CONTROL_PATH_DONE,     // 远程遥控路径完成
    EV_RECORD_REMOTE_CONTROL_PATH_FAIL,     // 远程遥控路径失败
    EV_START_ACC_MAPPING,                   // 开始自动ACC建图
    EV_STOP_ACC_MAPPING,                    // 停止ACC建图 
    EV_REQ_SAVE_CLEAN_RECORD,               // 请求保存清扫记录
    EV_REMOTE_CLEAR_PATH_DONE,              // 遥控清除路径完成

    EV_MOW_END,
    EV_MOW_FINISH,
    EV_TOO_LOW_BATTERY_TO_MOW,
    EV_MOW_CANNOT_ARRIVE,
    EV_START_WITHOUTGUIDE,

    EV_RECORD_REMOTE_CONTROL_PATH_CLOSE,   // 闭合事件
    EV_CONTINUE_RECORD_REMOTE_CONTROL_PATH, // 继续建图
    EV_FINISH_RECORD_REMOTE_CONTROL_PATH, // 请求完成建图

    EV_ERROR_RTK_BASE_SLOPE,
    EV_ERROR_RTK_BASE_MOVE,
    EV_ERROR_RTK_BASE_HAS_MOVED_OR_TILT,
    EV_VSLAM_FACTORY_ARUCO_RESULT,
    EV_TIMER_NET_TIME_UPDATE,
    EV_AWS_IOT_CONNECT_SUCCEED,
    EV_AWS_IOT_CONNECT_FAIL,
    EV_AWS_IOT_PUBLISH_TIMEOUT,
    EV_ERROR_CLEARCODE,
    EV_UI_SCREEN_ERROR_CLEAR,
    EV_FACTORY_RESET_SUCCESS,
    EV_OTA_FIRMWARE_START,
};

/**
 * @brief IOT需要上报的时间码
 */
const std::map<EV_ID, int> event_map {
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
    {EV_START_AUTO_BUILD_MAP_WARNNING,          1010},      // 开始自动建图，按键触发需要OK按键确认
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
    {EV_CAN_NOT_DO_SCHEDULE_ON_WORK,            1027},      // 割草中不能执行预约
    {EV_MOW_CANNOT_ARRIVE,                      1028},      // 割草区域无法到达
    {EV_ERROR_RTK_BASE_HAS_MOVED_OR_TILT,       1029},      // RTK基站移动或倾斜
    {EV_ERROR_RTK_BASE_MOVE,                    1029},      // RTK基站异常移动
    {EV_ERROR_RTK_BASE_SLOPE,                   1029},      // RTK基站异常倾斜
    {EV_NAVI_DOCK_SHELTERED,                    1031},      // 未检测到来自充电桩的红外信号，充电桩可能被遮挡
    {EV_FACTORY_RESET_SUCCESS,                  1032},      // 恢复出厂设置成功
    {EV_CAN_NOT_DO_TIME_WORK_IN_SLIENT_MODE,    1033},      // 勿扰模式不能执行预约
    {EV_BUILD_MAP_EXCEED_LIMIT,                 1034},      // 建图超过最大地图面积限制
    {EV_UPGRADE_MOVE_UNALLOWED,                 1035},      // 非充电状态和空闲状态不允许OTA升级
    {EV_RAINING_GO_BACK_CHARGE,                 1036},      // 下雨触发雨水回充
    {EV_RAIN_END_RESUME_MOW,                    1037},      // 雨停触发断点续割
    {EV_ERRO_RAIN_CAN_NOT_DO_TASK,              1038},      // 下雨不能启动任务
    {EV_ERROR_LOW_BATTERY_TO_DO_TASK,           1039},      // 电量太低不能启动任务
    {EV_ERROR_BLADE_LOST_DAMAGED,               1040},      // 刀片丢失或者损坏事件
    {EV_BUILD_MAP_START_FAIL_OFF_MAP,           1041},      // 扩建建图失败不在地图内
    {EV_ERROR_BUILD_MAP_NOT_START_FROM_CHARGER, 1042},      // 不在桩上启动建图
    {EV_ERROR_NO_MAP_START_GLOBAL_MOW,          1043},      // 地图异常，请在APP中查看解决方案
    {EV_FIRMWARE_UPGRADE_FAIL,                  1044},      // 固件升级失败
    {EV_ERROR_NAVI_INTO_FORBID_AREA,            1045},      // 机器无法规划离开禁区
    {EV_ERROR_START_TASK_OUT_BOUNDARY_MAP,      1045},      // 设备已处于边界外，请将设备移动到工作区域内
    {EV_ERROR_PHYSICAL_OUT_OF_SAFETY_FENCE,     1046},      // 设备越界，机器出安全栅栏
    {EV_CLEAN_NAVIMAP_DONE,                     1047},      // 删除地图完成
    {EV_NAVI_MAP_EXTEND_NEAR_LIMIT,             1048},      // 扩图接近距离限制
    {EV_NAVI_MAP_EXTEND_OUT_LIMIT,              1049},      // 扩图超过距离限制
    {EV_LOW_BATTERY_REMOTE_CTRL,                1050},      // 低电不能遥控割草
    {EV_PERCEP_FRONT_LEFT_DIRTY,                1051},      // 前视左侧摄像头脏污
    {EV_PERCEP_FRONT_RIGHT_DIRTY,               1052},      // 前视右侧摄像头脏污
    {EV_PERCEP_EDGE_LEFT_DIRTY,                 1053},      // 左延边摄像头脏污
    {EV_PERCEP_EDGE_RIGHT_DIRTY,                1054},      // 右延边摄像头脏污
    {EV_CHARGING_SPARK_ERROR,                   1055},      // 打火花事件
    {EV_BAT_CHARGE_TEMP_LOW,                    1056},      // 电池充电低温异常
    {EV_BAT_CHARGE_TEMP_HIGH,                   1057},      // 电池充电高温异常
    {EV_FIERD_NEED_HANDLE,                      1058},      // 触发打火累计次数提醒用户清理充电桩
};

/**
 * @brief 设备错误码
 */
const std::map<EV_ID, int> error_map {
    {EV_RELOCATION_FAIL,                        2000},      // 定位失败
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
    {EV_ERROR_NAVI_PLAN_TRAPPED,                2012},      // 机器无法规划离开困境
    {EV_ERROR_CAN_NOT_DO_TASK_ON_SLOPE,         2013},      // 斜坡不能启动
    {EV_LOCALIZATION_ERROR,                     2014},      // 定位异常，请确保设备在信号覆盖范围内
    {EV_ERROR_PHYSICAL_OUT_OF_MAP,              2015},      // 设备越界，机器出工作区域
    {EV_ERROR_LMOTOR_OVERVOLTAGE,               2016},      // 左轮电机过压
    {EV_ERROR_LMOTOR_LACKVOLTAGE,               2017},      // 左轮电机欠压
    {EV_ERROR_LMOTOR_OVERCURRENT,               2018},      // 左轮电机过流
    {EV_ERROR_LMOTOR_STALL,                     2019},      // 左轮电机堵转
    {EV_ERROR_LMOTOR_PHASEOUT,                  2020},      // 左轮电机断相
    {EV_ERROR_LMOTOR_SHORTPHASE,                2021},      // 左轮电机短相
    {EV_ERROR_LMOTOR_OVERVLOAD,                 2022},      // 左轮电机过载
    {EV_ERROR_LMOTOR_HALL,                      2023},      // 左轮电机霍尔异常
    {EV_ERROR_LMOTOR_TEMP,                      2024},      // 左轮电机温度异常
    {EV_ERROR_RMOTOR_OVERVOLTAGE,               2025},      // 右轮电机过压
    {EV_ERROR_RMOTOR_LACKVOLTAGE,               2026},      // 右轮电机欠压
    {EV_ERROR_RMOTOR_OVERCURRENT,               2027},      // 右轮电机过流
    {EV_ERROR_RMOTOR_STALL,                     2028},      // 右轮电机堵转
    {EV_ERROR_RMOTOR_PHASEOUT,                  2029},      // 右轮电机断相
    {EV_ERROR_RMOTOR_SHORTPHASE,                2030},      // 右轮电机短相
    {EV_ERROR_RMOTOR_OVERVLOAD,                 2031},      // 右轮电机过载
    {EV_ERROR_RMOTOR_HALL,                      2032},      // 右轮电机霍尔异常
    {EV_ERROR_RMOTOR_TEMP,                      2033},      // 右轮电机温度异常
    {EV_ERROR_LIFT_MOTOR_STUCK,                 2034},      // 升降电机卡住
    {EV_ERROR_LIFT_MOTOR_OVERCURRENT,           2035},      // 升降电机过流保护2035
    {EV_ERROR_LIFT_MOTOR_STALL,                 2036},      // 升降电机电机堵转保护
    {EV_ERROR_KIT_LIFT_MOTOR_ERR,               2037},      // 升降电机开路或短路
    {EV_ERROR_CUT_MOTOR_STUCK,                  2038},      // 刀盘电机卡住
    {EV_ERROR_CUT_MOTOR_STALL,                  2039},      // 刀盘电机堵转保护
    {EV_ERROR_KIT_CUT_MOTOR_ERR,                2040},      // 刀盘电机开路或短路
    {EV_ERROR_CUT_MOTOR_INITIALIZATION,         2041},      // 刀盘电机初始化失败
    {EV_ERROR_CUT_MOTOR_OVERVOLTAGE,            2042},      // 刀盘电机过压保护
    {EV_ERROR_CUT_MOTOR_UNDERVOLTAGE,           2043},      // 刀盘电机欠压保护
    {EV_ERROR_CUT_MOTOR_OVERCURRENT,            2044},      // 刀盘电机过流保护
    {EV_ERROR_WIPERMO_OVERCURRENT,              2045},      // 雨刮器电机过流
    {EV_ERROR_WIPERMO_SHORTPHASE,               2046},      // 雨刮器电机短路
    {EV_ERROR_BATTERY_DISCONNECT,               2047},      // 充电中电池异常
    {EV_ERROR_BATTERY_OVERVOLTAGE,              2048},      // 电池过压保护
    {EV_ERROR_BATTERY_UNDERVOLTAGE,             2049},      // 电池欠压保护
    {EV_ERROR_BATTERY_OVERCURRENT,              2050},      // 电池过流保护
    {EV_ERROR_BATTERY_CHARGING,                 2051},      // 电池充电保护
    {EV_ERROR_BATTERY_OVERTEMP,                 2052},      // 电池温度过高
    {EV_ERROR_BATTERY_UNDERTEMP,                2053},      // 电池温度过低
    {EV_RECORD_REMOTE_FORBID_PATH_FAIL,         2054},      // 遥控禁区失败
    {EV_ERROR_RTK_NOT_PAIR,                     2059},      // Lora模块未配对
    {EV_ERROR_EMERGENCY_STOP_NOT_RECOVERY,      2060},      // 触发安规
    {EV_ERROR_STOP_KEY,                         2060},      // 急停错误
    {EV_ERROR_CAMERA_HARD,                      2070},      // 摄像头硬件异常
    {EV_ERROR_LEAVE_CHARGER_FAIL,               2071},      // 下桩失败
    {EV_DUAL_CAMERA_DIRTY_ERROR,                2072},      // 前视双目相机遮挡
};

// TODO. 还需要再发送这种事件给服务器。
const std::map<EV_ID, int> spacial_map {
    {EV_ERROR_CAMERA_FRONT_LEFT,                3000},      // 前视左侧摄像头硬件错误
    {EV_ERROR_CAMERA_FRONT_RIGHT,               3001},      // 前视右侧摄像头硬件错误
    {EV_ERROR_CAMERA_EDGE_LEFT,                 3002},      // 左延边摄像头硬件错误
    {EV_ERROR_CAMERA_EDGE_RIGHT,                3003},      // 右延边摄像头硬件错误
};