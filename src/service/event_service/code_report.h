#pragma once

#include "event_def.h"
#include "event_bus.h"

#include <map>
#include <set>

/**
 * @brief IOT需要处理事件
 */
const EV_ID iot_events_list[] = {
    EV_BT_CONNECTED,
    EV_BT_CONNECTING,
    EV_BT_DISCONNECTED,
    EV_WIFI_CONFIG_SUCCESS,
    EV_WIFI_STA_CONNECTED_SUCCESS,
    EV_WIFI_STA_DISCONNECTED,
    EV_LORA_PAIR_SUCCESS,
    EV_LORA_PAIR_FAIL,
    EV_BUILD_MAP_DONE,
    EV_ERROR_MAP_BUILD_FAIL,
    EV_START_AUTO_BUILD_MAP_WARNNING,
    EV_START_REMOTE_CTRL_BUILD_MAP,
    EV_APP_START_ACC_MAP,
    EV_POINT_MOW_START,
    EV_MOW_FINISH,
    EV_MOW_START,
    EV_MOW_PAUSED,
    EV_MOW_RESUME,
    EV_AREA_MOW_START,
    EV_BACK_TO_CHARGER_START,
    EV_BACK_TO_CHARGER_PAUSED,
    EV_SCHEDULE_MOW_START,
    EV_LOW_BATTERY_FIND_CHARGER,
    EV_CHARGING,
    EV_FACTORY_RESET_START,
    EV_FIRMWARE_UPGRADE_DONE,
    EV_OTA_FIRMWARE_START,
    EV_RELOCATION_FAIL,
    EV_ERROR_NO_MAP_START_GLOBAL_MOW,
    EV_FIRMWARE_UPGRADE_FAIL,
    EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL,
    EV_START_FORM_FORBID_AREA,
    EV_ERROR_NAVI_INTO_FORBID_AREA,
    EV_ERROR_START_TASK_OUT_BOUNDARY_MAP,
    EV_ERROR_RTK_HARDWARE,
    EV_ERROR_RTK_COMM,
    EV_RTK_INIT_FAIL,
    EV_ERROR_COLLISION_STUCK,
    EV_ERROR_IMU_DATA,
    EV_ERROR_SENSOR_LIFT,
    EV_ERROR_PHYSICAL_TURNOVER,
    EV_LIFT_UP,
    EV_BACK_TO_CHARGER_FAIL,
    EV_ERROR_PHYSICAL_TRAPPED,
    EV_ERROR_CAN_NOT_DO_TASK_ON_SLOPE,
    EV_LOCALIZATION_ERROR,
    EV_ERROR_PHYSICAL_OUT_OF_MAP,
    EV_ERROR_PHYSICAL_OUT_OF_SAFETY_FENCE,
    EV_ERROR_LMOTOR_OVERVOLTAGE,
    EV_ERROR_LMOTOR_LACKVOLTAGE,
    EV_ERROR_LMOTOR_OVERCURRENT,
    EV_ERROR_LMOTOR_STALL,
    EV_ERROR_LMOTOR_PHASEOUT,
    EV_ERROR_LMOTOR_SHORTPHASE,
    EV_ERROR_LMOTOR_OVERVLOAD,
    EV_ERROR_LMOTOR_HALL,
    EV_ERROR_LMOTOR_TEMP,
    EV_ERROR_RMOTOR_OVERVOLTAGE,
    EV_ERROR_RMOTOR_LACKVOLTAGE,
    EV_ERROR_RMOTOR_OVERCURRENT,
    EV_ERROR_RMOTOR_STALL,
    EV_ERROR_RMOTOR_PHASEOUT,
    EV_ERROR_RMOTOR_SHORTPHASE,
    EV_ERROR_RMOTOR_OVERVLOAD,
    EV_ERROR_RMOTOR_HALL,
    EV_ERROR_RMOTOR_TEMP,
    EV_ERROR_LIFT_MOTOR_STUCK,
    EV_ERROR_LIFT_MOTOR_OVERCURRENT,
    EV_ERROR_LIFT_MOTOR_STALL,
    EV_ERROR_KIT_LIFT_MOTOR_ERR,
    EV_ERROR_CUT_MOTOR_STUCK,
    EV_ERROR_CUT_MOTOR_STALL,
    EV_ERROR_KIT_CUT_MOTOR_ERR,
    EV_ERROR_CUT_MOTOR_INITIALIZATION,
    EV_ERROR_CUT_MOTOR_OVERVOLTAGE,
    EV_ERROR_CUT_MOTOR_UNDERVOLTAGE,
    EV_ERROR_CUT_MOTOR_OVERCURRENT,
    EV_ERROR_WIPERMO_OVERCURRENT,
    EV_ERROR_WIPERMO_SHORTPHASE,
    EV_ERROR_BATTERY_DISCONNECT,
    EV_ERROR_BATTERY_OVERVOLTAGE,
    EV_ERROR_BATTERY_UNDERVOLTAGE,
    EV_ERROR_BATTERY_OVERCURRENT,
    EV_ERROR_BATTERY_CHARGING,
    EV_ERROR_BATTERY_OVERTEMP,
    EV_ERROR_BATTERY_UNDERTEMP,
    EV_WIFI_STA_CONNECTED_FAIL,
    EV_BT_DISTRIBUTION_NETWORK,
    EV_WIFI_AP_CREATE_SUCCESS,
    EV_4G_CONNECTED,
    EV_4G_DISCONNECTED,
    EV_GPS_CONNECTED,
    EV_GPS_DISCONNECTED,
    EV_BT_USER_ID,
    EV_LOCATION_PATH_UPDATA,
    EV_MAP_IOT_UPLOAD,
    EV_MS_UPDATA,
    EV_ERROR_CLEARCODE,
    EV_START_RECORD_REMOTE_CONTROL_PATH,
    EV_RECORD_REMOTE_CONTROL_PATH_DONE,
    EV_RECORD_REMOTE_FORBID_PATH_DONE,
    EV_REQ_SAVE_CLEAN_RECORD,
    EV_SET_TIMETACTICS_CHANGE,
    EV_ANTI_LOSS_POSE_UPDATE,
    EV_FIRMWARE_UPGRADE_DOWNLOAD_SUCCESS,
    EV_CLEAN_NAVIMAP_DONE,
    EV_UI_START,
    EV_FACTORY_RESET_SUCCESS,
    EV_UI_CUTTER_DONE,
    EV_DEBUGER_FIRMWARE_DOWNLOAD_SUCCESS,
    EV_DEBUGER_FIRMWARE_DOWNLOAD_FAIL,
    EV_CAN_NOT_DO_SCHEDULE_ON_WORK,
    EV_MOW_CANNOT_ARRIVE,
    EV_ERROR_RTK_BASE_HAS_MOVED_OR_TILT,
    EV_ERROR_RTK_BASE_MOVE,
    EV_ERROR_RTK_BASE_SLOPE,
    EV_ERROR_EMERGENCY_STOP_NOT_RECOVERY,
    EV_NAVI_DOCK_SHELTERED,
    EV_CAN_NOT_DO_TIME_WORK_IN_SLIENT_MODE,
    EV_BUILD_MAP_EXCEED_LIMIT,
    EV_UPGRADE_MOVE_UNALLOWED,
    EV_RAINING_GO_BACK_CHARGE,
    EV_RAIN_END_RESUME_MOW,
    EV_ERRO_RAIN_CAN_NOT_DO_TASK,
    EV_UI_SCREEN_ERROR_CLEAR,
    EV_GPS_CONNECTING,
    EV_STOP_GO_TARGET_POINT_CMD,
    EV_AWS_IOT_CONNECT_SUCCEED,
    EV_RECORD_REMOTE_FORBID_PATH_FAIL,
    EV_USER_SHUTDOWN,
    EV_ERROR_NAVI_PLAN_TRAPPED,
    EV_UPDATE_TRACK_POINT,
    EV_LONG_TIME_NO_REMOTE_CTRL,
    EV_BUILD_MAP_ACC_TO_REMOTE,
    EV_BUILD_MAP_REMOTE_TO_ACC,
    EV_AWS_IOT_CONNECT_FAIL,
    EV_AWS_IOT_PUBLISH_TIMEOUT,
    EV_AUTO_BUILD_MAP_START,
    EV_BUILD_MAP_START_FAIL_OFF_MAP,
    EV_ERROR_BUILD_MAP_NOT_START_FROM_CHARGER,
    EV_ERROR_LOW_BATTERY_TO_DO_TASK,
    EV_ERROR_LEAVE_CHARGER_FAIL,
    EV_ERROR_RTK_NOT_PAIR,
    EV_ERROR_BLADE_LOST_DAMAGED,
    EV_REMOTE_CLEAR_PATH_DONE,
    EV_VSLAM_FACTORY_ARUCO_RESULT,
    EV_TIMER_NET_TIME_UPDATE,
    EV_RECORD_REMOTE_CONTROL_PATH_CLOSE,
    EV_CONTINUE_RECORD_REMOTE_CONTROL_PATH,     // 继续遥控建图标记地图
    EV_FINISH_RECORD_REMOTE_CONTROL_PATH,       // 完成遥控建图标记地图
    EV_NAVI_MAP_EXTEND_NEAR_LIMIT,
    EV_NAVI_MAP_EXTEND_OUT_LIMIT,
    EV_ERROR_CAMERA_FRONT_LEFT,                // 前视左侧摄像头硬件错误
    EV_ERROR_CAMERA_FRONT_RIGHT,               // 前视右侧摄像头硬件错误
    EV_ERROR_CAMERA_EDGE_LEFT,                 // 左延边摄像头硬件错误
    EV_ERROR_CAMERA_EDGE_RIGHT,                // 右延边摄像头硬件错误
    EV_LOW_BATTERY_REMOTE_CTRL,                // 低电不能遥控割草
    EV_PERCEP_FRONT_LEFT_DIRTY,                // 前视左侧摄像头脏污
    EV_PERCEP_FRONT_RIGHT_DIRTY,               // 前视右侧摄像头脏污
    EV_PERCEP_EDGE_LEFT_DIRTY,                 // 左延边摄像头脏污
    EV_PERCEP_EDGE_RIGHT_DIRTY,                // 右延边摄像头脏污
    EV_ERROR_CAMERA_HARD,                      // 摄像头硬件异常
    EV_DELETE_SUB_REGION_DONE,                 // 删除子图完成
    EV_DELETE_SUB_REGION_FAIL,                 // 删除子图失败
    EV_RESULT_PIN_VERIFICATION,                // PIN码校验结果
    EV_CHARGING_SPARK_ERROR,                   // 充电桩打火的错误
    EV_DUAL_CAMERA_DIRTY_ERROR,                // 前视双目相机遮挡
    EV_MOW_STATUS_CHANGE,                      // 割草状态改变
    EV_NAVI_CREATE_EBRIDGE_SUCCESS,            // 电子桥更新
    EV_MAINTENANCE_CHECK_4G,                   // 4G自检指令
    EV_GO_EDIT_MAP_POINT_SUCCESS,              // 编辑地图定点到达成功
    EV_GO_EDIT_MAP_POINT_FAIL,                 // 编辑地图定点到达失败
    EV_NAVI_UPDATE_RIDABLE_BORDER_PARAM,       // 更新骑线区域属性
    EV_CLEAN_MODE_CMD_SUCCESS,                 // 进入清洁模式成功
    EV_CLEAN_MODE_CMD_FAIL,                    // 进入清洁模式失败
    EV_NAVI_UPDATE_PARAM,                      // 更新分区属性
    EV_BAT_CHARGE_TEMP_LOW,                    // 电池充电低温异常
    EV_BAT_CHARGE_TEMP_HIGH,                   // 电池充电高温异常
    EV_FIERD_NEED_HANDLE,                      // 触发打火累计次数提醒用户清理充电桩
    EV_NAVI_MAP_LOAD_SUCCESS,                  // 地图加载完成
    EV_ERROR_STOP_KEY,                         // 急停错误
    EV_MOW_PATH_ID_CHANGE,                     // 割草path_id改变
    EV_MOWER_DEBUGGER_AREA_SET,                // 支持上位机对割草区域操作
    EV_DEBUGER_FIRMWARE_DOWNLOAD_START,        // OTA固件下载
    EV_DEBUGER_FIRMWARE_DOWNLOAD_PROGRESS,     // OTA固件下载进度
    EV_ACTIVE_MOW_REGION,                      // 激活预约割草区域
    EV_ACTIVE_MOW_AUTO_REGION,                 // 激活预约自动割草区域
    EV_UPDATE_SYSTEM_TIME_DONE,                // 更新系统时间完成
    EV_UI_BORAD_INFO_REQUEST,                  //ui面板信息获取请求
    EV_SHUTDOWN,                               // 关机
    EV_WORK_MODE_CHANGE,                       // 工作模式改变，带一字节的模式
    EV_UPDATE_RTK_BASE_INFO,                   // carrier节点回复基站星图数据
    EV_NAVI_DUMP_GRASS_REMOVE_EID,             // 扩建地图时删除图内倒草区对应的电子桥
    EV_LDSLAM_RELOC_PT_LACK,                   // 雷达埋点：雷达重定位失败（包括伪裝重定位），有效点数小于阈值
    EV_LDSLAM_QUAL_INIT_FAIL,                  // 雷达埋点：雷达跟踪质量,雷达初始化失败
    EV_LDSLAM_MAP_STATUS_ERR,                  // 雷达埋点：建图报错
    EV_LDSLAM_SENSOR_LIDAR_LESS,               // 雷达埋点：雷达数据异常,雷达原始点云过少
    EV_ERROR_LIDAR_FAILURE_TIMEOUT,            // lidar失效超时
    EV_NAVI_ELECTRONIC_BRIDGE_LENGTH_EXCEED_LIMIT, // 建电子桥超过最大电子桥长度限制
    EV_NAVI_DUMP_GRASS_DISABLE_REGION,         // 地图编辑时设置失效倒草区域
    EV_NAVI_DUMP_GRASS_REMOVE_REGION,          // 地图编辑时删除倒草区
    EV_CHILD_LOCK_CHANGE,                      // 童锁开关状态变化(home短按后长按mow键3秒切换)
    EV_MAINTENANCE_CHECK_STATE,                // 维修自检状态
};

/**
 * @brief IOT需要上报的事件码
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
    {EV_ERROR_RTK_BASE_HAS_MOVED_OR_TILT,       1070},      // RTK基站移动或倾斜
    {EV_ERROR_RTK_BASE_MOVE,                    1029},      // RTK基站异常移动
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
    {EV_ERROR_RTK_QUAL_LOW,                     1059},      // RTK信号差
    {EV_ERROR_START_POINT_ON_CHARGER,           1060},      // 桩上不能启动定点割草
    {EV_SCHEDULE_MOW_END,                       1061},      // 预约割草时间到了 结束预约割草提示
    // {EV_4G_DATA_PLAN_EXPIRED,                   1062},      // 4G数据套餐过期,后台发出消息,占位避免消息码定义重复
    {EV_CAN_NOT_OPERATE_DURING_OTA,             1063},      // OTA升级中不能操作
    // {EV_4G_DATA_PLAN_EXPIRING,                  1064},      // 4G套餐即将到期
    {EV_GRASS_BOX_FULL,                         1065},      // 集草框已满
    {EV_MOW_START_WITH_GRASS_BAG,               1066},      // 带集草袋开始割草
    {EV_MOW_FINISH_WITH_GRASS_BAG,              1067},      // 带集草袋完成割草
    {EV_NAVI_DUMP_GRASS_FAIL,                   1068},      // 割草失败
    {EV_RAIN_WHEN_BUILD_MAP,                    1069},      // 建图过程中下雨
    {EV_NAVI_ELECTRONIC_BRIDGE_LENGTH_EXCEED_LIMIT,  1072}, // 建电子桥超过最大电子桥长度限制
    {EV_WORK_MODE_CHANGE,                       1073},      // 工作模式改变
    {EV_ERROR_RTK_BASE_SLOPE,                   1074},      // RTK基站异常倾斜
    {EV_CPU_FREQUENCY_ABNORMAL,                 1075},      // CPU温度搞频率异常，机器会回充
    {EV_CPU_TEMP_RECOVER_RESUME_MOW,            1076},      // CPU温度恢复继续工作
    {EV_CPU_TEMP_HIGH_CAN_NOT_WORK,             1077},      // CPU温度过高不能工作
    {EV_NAVI_SET_DUMP_AREA_STOP,                1081},      // 设置倒草区域停止
    {EV_NAVI_CREATE_EBRIDGE_STOP,               1082},      // 创建电子桥停止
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
    {EV_ERROR_STOP_KEY,                         2061},      // 急停错误
    {EV_ERROR_CAMERA_HARD,                      2070},      // 摄像头硬件异常
    {EV_ERROR_LEAVE_CHARGER_FAIL,               2071},      // 下桩失败
    {EV_DUAL_CAMERA_DIRTY_ERROR,                2072},      // 前视双目相机遮挡
    {EV_ERROR_PHYSICAL_KEY_OFF,                 2073},      // 物理开关被拔离异常
    {EV_ERROR_BATTERY_NO_INSTALL,               2074},      // 电池未安装
    {EV_ERROR_RTK_BASE_RTK_COMM,                2075},      // RTK基站RTK模块通讯异常
    {EV_ERROR_RTK_BASE_IMU_COMM,                2076},      // RTK基站IMU通讯异常
    {EV_ERROR_LORA_MOBILE_LORA_COMM,            2077},      // LORA移动站LORA模块通讯异常
    {EV_ERROR_RTK_MOBILE_RTK_COMM,              2078},      // RTK移动站RTK模块通讯异常
    {EV_ERROR_RTK_MOBILE_RTK_TIMEOUT,           2079},      // RTK移动站RTK模块通讯超时
    {EV_ERROR_RTK_FAILURE_TIMEOUT,              2080},      // RTK失效超时
    {EV_ERROR_LORA_MOBILE_NOT_PAIR,             2081},      // LORA移动站未配对
    {EV_ERROR_CUT_MOTOR_TEMP,                   2082},      // 刀盘电机温度异常
    {EV_ERROR_CUT_MOTOR_PHASEOUT,               2083},      // 刀盘电机断相
    {EV_ERROR_CUT_MOTOR_OVERVLOAD,              2084},      // 刀盘电机过载
    {EV_ERROR_CUT_MOTOR_BASEVOLTAGE,            2085},      // 刀盘电机基准电压异常
    {EV_ERROR_CUT_MOTOR_HALL,                   2086},      // 刀盘电机霍尔异常
    {EV_ERROR_CUT_MOTOR_OVERSPEED,              2087},      // 刀盘电机超速
    {EV_ERROR_MAIN_BOARD_COMMUNICATION,         2088},      // 主板通讯异常
    {EV_ERROR_RX_STATE,                         2089},      // 倒草电机接收总线断线
    {EV_ERROR_MOTORBREAK_300MA_UP,              2090},      // 倒草电机上行失效
    {EV_ERROR_MOTORBREAK_300MA_DOWN,            2091},      // 倒草电机下行失效
    {EV_ERROR_OVER_CURRENT,                     2092},      // 倒草电机过流
    {EV_ERROR_MOTORBREAK_ADC,                   2093},      // 倒草电机ADC检测线断
    {EV_ERROR_MOTORBREAK_MOTOR_6000MA,          2094},      // 倒草电机motord断线6A
    {EV_ERROR_POWLOW_FG,                        2095},      // 倒草电机低电压标志位
    {EV_ERROR_NO_DUMP_AREA_TO_DO_WORK,          2096},      // 无倒草区无法工作
    {EV_ERROR_NO_GRASS_BAG_AND_SHIELD_TO_DO_WORK,2097},     // 无集草器无挡草板无法工作
    {EV_ERROR_NO_GRASS_BAG_TO_DO_WORK,          2098},      // 点了集草，但无集草袋无法工作
    {EV_ERROR_LIFT_TOP_LOSS,                    2099},      // 升降电机到顶检测故障
    {EV_NAVI_GOTO_DUMPING_FAIL,                 2100},      // 倒草区不可达
    {EV_GRASS_BAG_PLUG_OUT_WHILE_WORKING,       2101},      // 工作中集草框被取出
    {EV_ERROR_UI_BOARD_COMM,                    2102},      // UI板通讯异常
    {EV_LIDAR_FAILURE_TIME_OUT,                 2103},      // 激光雷达故障超时
    {EV_LIDAR_COMMUNICATION_ERROR,              2104},      // 雷达通信异常
    {EV_LIDAR_PPS_LOSS,                         2105},      // 雷达PPS信号丢失
    {EV_LIDAR_GNSS_LOSS,                        2106},      // 雷达同步时间数据丢失
    {EV_LIDAR_RPM_ABNORMAL,                     2107},      // 雷达转速异常
    {EV_LIDAR_STALL,                            2108},      // 雷达堵转
    {EV_LIDAR_VOLTAGE_ABNORMAL,                 2109},      // 雷达供电电压异常
    {EV_LIDAR_PHASE_LOSS,                       2110},      // 雷达相位丢失
    {EV_LIDAR_LOW_TEMP,                         2111},      // 雷达低温异常
    {EV_LIDAR_HIGH_TEMP,                        2112},      // 雷达高温异常
    {EV_LIDAR_INTENSITY_19_ERROR,               2113},      // 雷达近距离障碍物
    {EV_ERROR_MILLIMETER_WAVE_BREAK,               2114},      // 毫米波损坏或断线
    {EV_ERROR_MILLIMETER_WAVE_BLIND_LONGTIME,      2115},      // 毫米波长时间盲区触发
    {EV_ERROR_MILLIMETER_WAVE_NO_IRON,             2116},      // 毫米波无底部铁片
    {EV_ERROR_UP_OC_BREAK,                         2118},      // 上行光耦损坏 
    {EV_ERROR_DOWN_OC_BREAK,                       2119},      // 下行光耦损坏
    {EV_ERROR_GRASS_HALL_BREAK,                    2120},      // 集草框霍尔损坏
    {EV_ERROR_DEFLECTOR_HALL_BREAK,                2121},      // 挡草板霍尔损坏
    {EV_LDSLAM_BUILD_MAP_FAIL,                     2123},      // 雷达建图失败
    {EV_ERROR_BUILD_DUMP_ZONE_NOT_START_FROM_MAP,  2124},      // 创建倒草区需要从图内启动
    {EV_ERROR_LMOTOR_BASEVOLTAGE,                  2125},      // 左轮电机基准电压异常
    {EV_ERROR_LMOTOR_OVERSPEED,                    2126},      // 左轮电机超速
    {EV_ERROR_RMOTOR_BASEVOLTAGE,                  2127},      // 右轮电机基准电压异常
    {EV_ERROR_RMOTOR_OVERSPEED,                    2128},      // 右轮电机超速
    {EV_GRASS_SHIELD_PLUG_OUT_WHILE_WORKING,       2129},      // 工作中挡草板被取出
    {EV_PERCEP_STEREO_OCCU,                     2130},      // 未进入RTK模式，相机被遮挡，由感知发出事件
    {EV_PERCEP_STEREO_LITTLE_OCCU,              2131},      // 相机被遮挡，且遮挡分割面积较小，由感知发出事件
    {EV_PERCEP_STEREO_MIDDLE_OCCU,              2132},      // 相机被遮挡，且遮挡分割面积适中，由感知发出事件
    {EV_PERCEP_STEREO_FULL_OCCU,                2133},      // 相机被遮挡，且遮挡分割面积较大，由感知发出事件
    {EV_PERCEP_STEREO_DIRTY_CLOSE,              2134},      // 用户未启用RTK模式，由规控发出事件
    {EV_PERCEP_STEREO_DIRTY_NO_RTKMAP,          2135},      // 进入rtk模式，没有历史rtk图层
    {EV_PERCEP_STEREO_DIRTY_BAD_RTK,            2136},      // 进入RTK模式后，RTK信号不稳定
    {EV_PERCEP_STEREO_DIRTY_AFTER_MOW,          2137},      // RTK模式切割完成后仍然处于遮挡状态，原地报错
    {EV_RELOCATION_FAIL_LORA_DISCONNECT,        2138},      // RTK==1，lora断连
    {EV_RELOCATION_FAIL_LOW_CONFIDENCE,         2139},      // RTK==4，置信度<4，置信度低
    {EV_RELOCATION_FAIL_NO_FIX,                 2140},      // RTK>1 && RTK!=4，未固定
    {EV_RELOCATION_FAIL_NO_ACTION,              2141},      // 是否有重定位动作
    {EV_RELOCATION_FAIL_RTK_STATE,              2142},      // 报错时RTK状态，置信度，龄期
    {EV_ERROR_RTK_COMM_LORA_DISCONNECT,         2143},      // 1、RTK==1，lora断连超15分钟
    {EV_ERROR_RTK_COMM_LOW_CONFIDENCE,          2144},      // 2、RTK==4，置信度==0，置信度低超15分钟
    {EV_ERROR_RTK_COMM_NO_FIX,                  2145},      // 3、RTK>1 && RTK!=4，未固定超15分钟
    {EV_ERROR_RTK_COMM_RTKVIO_FAIL,             2146},      // 4、rtk和vio均失效达到5分钟，大概率是夜间
    {EV_ERROR_RTK_COMM_RTK_STATE,               2147},      // 5、报错时RTK状态，置信度，龄期
    {EV_RTK_INIT_FAIL_LORA_DISCONNECT,          2148},      // 1、RTK==1，lora断连
    {EV_RTK_INIT_FAIL_LOW_CONFIDENCE,           2149},      // 2、RTK==4，置信度==0，置信度低
    {EV_RTK_INIT_FAIL_NO_FIX,                   2150},      // 3、RTK>1 && RTK!=4，未固定
    {EV_RTK_INIT_FAIL_NO_DONE,                  2151},      // 4、是否完成下桩
    {EV_RTK_INIT_FAIL_NRTK,                     2152},      // 5、是否使用NRTK初始化
    {EV_RTK_INIT_FAIL_RTK_STATE,                2153},      // 6、报错时RTK状态，置信度，龄期
    {EV_ERROR_EDGE_CUT_MOTOR_OVERVOLTAGE,       2155},      // 打边刀盘电机过压
    {EV_ERROR_EDGE_CUT_MOTOR_LACKVOLTAGE,       2156},      // 打边刀盘电机欠压
    {EV_ERROR_EDGE_CUT_MOTOR_OVERCURRENT,       2157},      // 打边刀盘电机过流
    {EV_ERROR_EDGE_CUT_MOTOR_STALL,             2158},      // 打边刀盘电机堵转
    {EV_ERROR_EDGE_CUT_MOTOR_PHASEOUT,          2159},      // 打边刀盘电机断相
    {EV_ERROR_EDGE_CUT_MOTOR_SHORTPHASE,        2160},      // 打边刀盘电机短相
    {EV_ERROR_EDGE_CUT_MOTOR_OVERVLOAD,         2161},      // 打边刀盘电机过载
    {EV_ERROR_EDGE_CUT_MOTOR_BASEVOLTAGE,       2162},      // 打边刀盘电机基准电压异常
    {EV_ERROR_EDGE_CUT_MOTOR_HALL,              2163},      // 打边刀盘电机霍尔异常
    {EV_ERROR_EDGE_CUT_MOTOR_TEMP,              2164},      // 打边刀盘电机温度异常
    {EV_ERROR_EDGE_CUT_MOTOR_OVERSPEED,         2165},      // 打边刀盘电机超速
    {EV_ERROR_EDGE_STRETCH_MOTOR_OVERVOLTAGE,   2166},      // 打边伸缩电机过压
    {EV_ERROR_EDGE_STRETCH_MOTOR_LACKVOLTAGE,   2167},      // 打边伸缩电机欠压
    {EV_ERROR_EDGE_STRETCH_MOTOR_OVERCURRENT,   2168},      // 打边伸缩电机过流
    {EV_ERROR_EDGE_STRETCH_MOTOR_STALL,         2169},      // 打边伸缩电机堵转
    {EV_ERROR_EDGE_STRETCH_MOTOR_PHASEOUT,      2170},      // 打边伸缩电机断相
    {EV_ERROR_EDGE_STRETCH_MOTOR_SHORTPHASE,    2171},      // 打边伸缩电机短相
    {EV_ERROR_EDGE_STRETCH_MOTOR_OVERVLOAD,     2172},      // 打边伸缩电机过载
    {EV_ERROR_EDGE_STRETCH_MOTOR_BASEVOLTAGE,   2173},      // 打边伸缩电机基准电压异常
    {EV_ERROR_EDGE_STRETCH_MOTOR_HALL,          2174},      // 打边伸缩电机霍尔异常
    {EV_ERROR_EDGE_STRETCH_MOTOR_TEMP,          2175},      // 打边伸缩电机温度异常
    {EV_ERROR_EDGE_STRETCH_MOTOR_OVERSPEED,     2176},      // 打边伸缩电机超速
    {EV_ERROR_FLMOTOR_OVERVOLTAGE,              2177},      // 左前轮电机过压
    {EV_ERROR_FLMOTOR_LACKVOLTAGE,              2178},      // 左前轮电机欠压
    {EV_ERROR_FLMOTOR_OVERCURRENT,              2179},      // 左前轮电机过流
    {EV_ERROR_FLMOTOR_STALL,                    2180},      // 左前轮电机堵转
    {EV_ERROR_FLMOTOR_PHASEOUT,                 2181},      // 左前轮电机断相
    {EV_ERROR_FLMOTOR_SHORTPHASE,               2182},      // 左前轮电机短相
    {EV_ERROR_FLMOTOR_OVERVLOAD,                2183},      // 左前轮电机过载
    {EV_ERROR_FLMOTOR_BASEVOLTAGE,              2184},      // 左前轮电机基准电压异常
    {EV_ERROR_FLMOTOR_HALL,                     2185},      // 左前轮电机霍尔异常
    {EV_ERROR_FLMOTOR_TEMP,                     2186},      // 左前轮电机温度异常
    {EV_ERROR_FLMOTOR_OVERSPEED,                2187},      // 左前轮电机超速
    {EV_ERROR_FRMOTOR_OVERVOLTAGE,              2188},      // 右前轮电机过压
    {EV_ERROR_FRMOTOR_LACKVOLTAGE,              2189},      // 右前轮电机欠压
    {EV_ERROR_FRMOTOR_OVERCURRENT,              2190},      // 右前轮电机过流
    {EV_ERROR_FRMOTOR_STALL,                    2191},      // 右前轮电机堵转
    {EV_ERROR_FRMOTOR_PHASEOUT,                 2192},      // 右前轮电机断相
    {EV_ERROR_FRMOTOR_SHORTPHASE,               2193},      // 右前轮电机短相
    {EV_ERROR_FRMOTOR_OVERVLOAD,                2194},      // 右前轮电机过载
    {EV_ERROR_FRMOTOR_BASEVOLTAGE,              2195},      // 右前轮电机基准电压异常
    {EV_ERROR_FRMOTOR_HALL,                     2196},      // 右前轮电机霍尔异常
    {EV_ERROR_FRMOTOR_TEMP,                     2197},      // 右前轮电机温度异常
    {EV_ERROR_FRMOTOR_OVERSPEED,                2198},      // 右前轮电机超速
    {EV_ERROR_FLSTEER_OVERVOLTAGE,              2199},      // 左前舵机过压
    {EV_ERROR_FLSTEER_LACKVOLTAGE,              2200},      // 左前舵机欠压
    {EV_ERROR_FLSTEER_OVERCURRENT,              2201},      // 左前舵机过流
    {EV_ERROR_FLSTEER_STALL,                    2202},      // 左前舵机堵转
    {EV_ERROR_FLSTEER_PHASEOUT,                 2203},      // 左前舵机断相
    {EV_ERROR_FLSTEER_SHORTPHASE,               2204},      // 左前舵机短相
    {EV_ERROR_FLSTEER_OVERVLOAD,                2205},      // 左前舵机过载
    {EV_ERROR_FLSTEER_BASEVOLTAGE,              2206},      // 左前舵机基准电压异常
    {EV_ERROR_FLSTEER_HALL,                     2207},      // 左前舵机霍尔异常
    {EV_ERROR_FLSTEER_TEMP,                     2208},      // 左前舵机温度异常
    {EV_ERROR_FLSTEER_OVERSPEED,                2209},      // 左前舵机超速
    {EV_ERROR_FRSTEER_OVERVOLTAGE,              2210},      // 右前舵机过压
    {EV_ERROR_FRSTEER_LACKVOLTAGE,              2211},      // 右前舵机欠压
    {EV_ERROR_FRSTEER_PHASEOUT,                 2212},      // 右前舵机断相
    {EV_ERROR_FRSTEER_SHORTPHASE,               2213},      // 右前舵机短相
    {EV_ERROR_FRSTEER_OVERVLOAD,                2214},      // 右前舵机过载
    {EV_ERROR_FRSTEER_BASEVOLTAGE,              2215},      // 右前舵机基准电压异常
    {EV_ERROR_FRSTEER_HALL,                     2216},      // 右前舵机霍尔异常
    {EV_ERROR_FRSTEER_TEMP,                     2217},      // 右前舵机温度异常
    {EV_ERROR_FRSTEER_OVERSPEED,                2218},      // 右前舵机超速
    {EV_ERROR_CUT_MOTOR_B_OVERVOLTAGE,          2219},      // 刀盘B电机过压
    {EV_ERROR_CUT_MOTOR_B_UNDERVOLTAGE,         2220},      // 刀盘B电机欠压
    {EV_ERROR_CUT_MOTOR_B_OVERCURRENT,          2221},      // 刀盘B电机过流
    {EV_ERROR_CUT_MOTOR_B_STALL,                2222},      // 刀盘B电机堵转
    {EV_ERROR_CUT_MOTOR_B_PHASEOUT,             2223},      // 刀盘B电机断相
    {EV_ERROR_CUT_MOTOR_B_OVERVLOAD,            2224},      // 刀盘B电机过载
    {EV_ERROR_CUT_MOTOR_B_BASEVOLTAGE,          2225},      // 刀盘B电机基准电压异常
    {EV_ERROR_CUT_MOTOR_B_HALL,                 2226},      // 刀盘B电机霍尔异常
    {EV_ERROR_CUT_MOTOR_B_TEMP,                 2227},      // 刀盘B电机温度异常
    {EV_ERROR_CUT_MOTOR_B_OVERSPEED,            2228},      // 刀盘B电机超速
    {EV_ERROR_FLMOTOR_OVERVOLTAGE,              2229},      // 左前轮电机过压
    {EV_ERROR_FLMOTOR_LACKVOLTAGE,              2230},      // 左前轮电机欠压
    {EV_ERROR_FLMOTOR_OVERCURRENT,              2231},      // 左前轮电机过流
    {EV_ERROR_FLMOTOR_STALL,                    2232},      // 左前轮电机堵转
    {EV_ERROR_FLMOTOR_PHASEOUT,                 2233},      // 左前轮电机断相
    {EV_ERROR_FLMOTOR_SHORTPHASE,               2234},      // 左前轮电机短相
    {EV_ERROR_FLMOTOR_OVERVLOAD,                2235},      // 左前轮电机过载
    {EV_ERROR_FLMOTOR_BASEVOLTAGE,              2236},      // 左前轮电机基准电压异常
    {EV_ERROR_FLMOTOR_HALL,                     2237},      // 左前轮电机霍尔异常
    {EV_ERROR_FLMOTOR_TEMP,                     2238},      // 左前轮电机温度异常
    {EV_ERROR_FLMOTOR_OVERSPEED,                2239},      // 左前轮电机超速
    {EV_ERROR_FRMOTOR_OVERVOLTAGE,              2240},      // 右前轮电机过压
    {EV_ERROR_FRMOTOR_LACKVOLTAGE,              2241},      // 右前轮电机欠压
    {EV_ERROR_FRMOTOR_OVERCURRENT,              2242},      // 右前轮电机过流
    {EV_ERROR_FRMOTOR_STALL,                    2243},      // 右前轮电机堵转
    {EV_ERROR_FRMOTOR_PHASEOUT,                 2244},      // 右前轮电机断相
    {EV_ERROR_FRMOTOR_SHORTPHASE,               2245},      // 右前轮电机短相
    {EV_ERROR_FRMOTOR_OVERVLOAD,                2246},      // 右前轮电机过载
    {EV_ERROR_FRMOTOR_BASEVOLTAGE,              2247},      // 右前轮电机基准电压异常
    {EV_ERROR_FRMOTOR_HALL,                     2248},      // 右前轮电机霍尔异常
    {EV_ERROR_FRMOTOR_TEMP,                     2249},      // 右前轮电机温度异常
    {EV_ERROR_FRMOTOR_OVERSPEED,                2250},      // 右前轮电机超速
    {EV_ERROR_FLSTEER_OVERVOLTAGE,              2251},      // 左前舵机过压
    {EV_ERROR_FLSTEER_LACKVOLTAGE,              2252},      // 左前舵机欠压
    {EV_ERROR_FLSTEER_OVERCURRENT,              2253},      // 左前舵机过流
    {EV_ERROR_FLSTEER_STALL,                    2254},      // 左前舵机堵转
    {EV_ERROR_FLSTEER_PHASEOUT,                 2255},      // 左前舵机断相
    {EV_ERROR_FLSTEER_SHORTPHASE,               2256},      // 左前舵机短相
    {EV_ERROR_FLSTEER_OVERVLOAD,                2257},      // 左前舵机过载
    {EV_ERROR_FLSTEER_BASEVOLTAGE,              2258},      // 左前舵机基准电压异常
    {EV_ERROR_FLSTEER_HALL,                     2259},      // 左前舵机霍尔异常
    {EV_ERROR_FLSTEER_TEMP,                     2260},      // 左前舵机温度异常
    {EV_ERROR_FLSTEER_OVERSPEED,                2261},      // 左前舵机超速
    {EV_ERROR_FRSTEER_OVERVOLTAGE,              2262},      // 右前舵机过压
    {EV_ERROR_FRSTEER_LACKVOLTAGE,              2263},      // 右前舵机欠压
    {EV_ERROR_FRSTEER_OVERCURRENT,              2264},      // 右前舵机过流
    {EV_ERROR_FRSTEER_STALL,                    2265},      // 右前舵机堵转
    {EV_ERROR_FRSTEER_PHASEOUT,                 2266},      // 右前舵机断相
    {EV_ERROR_FRSTEER_SHORTPHASE,               2267},      // 右前舵机短相
    {EV_ERROR_FRSTEER_OVERVLOAD,                2268},      // 右前舵机过载
    {EV_ERROR_FRSTEER_BASEVOLTAGE,              2269},      // 右前舵机基准电压异常
    {EV_ERROR_FRSTEER_HALL,                     2270},      // 右前舵机霍尔异常
    {EV_ERROR_FRSTEER_TEMP,                     2271},      // 右前舵机温度异常
    {EV_ERROR_FRSTEER_OVERSPEED,                2272},      // 右前舵机超速
};

// 相机异常事件码，仅用于后台统计，不提示用户
const std::map<EV_ID, int> spacial_map {
    {EV_ERROR_CAMERA_FRONT_LEFT,                3000},      // 前视左侧摄像头硬件错误
    {EV_ERROR_CAMERA_FRONT_RIGHT,               3001},      // 前视右侧摄像头硬件错误
    {EV_ERROR_CAMERA_EDGE_LEFT,                 3002},      // 左延边摄像头硬件错误
    {EV_ERROR_CAMERA_EDGE_RIGHT,                3003},      // 右延边摄像头硬件错误
};