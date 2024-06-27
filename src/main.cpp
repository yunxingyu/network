#include "data_protocol.h"
#include "data_common.h"
#include "date_time.h"
#include "default_config.h"
#include "event_bus.h"
#include "event_def.h"
#include "ld_log.h"
#include "math.h"
#include "mower_def.h"
#include "shm_cfg.h"
#include "shm_mod.h"
#include "shm_mpmc_frame.h"
#include "system_utils.h"
#include "system_log.h"
#include <file_utils.h>
#include <stdio.h>
#include <stdlib.h>
#include <thread>
#include <mutex>
#include "wifi_config.h"
#include "aws_iot.h"
#include "http_client.h"
#include "jsoncpp/json/json.h"
#include "shm_area.h"
#include "mowpack_version.h"
#include "comm_version.h"
#include "value_monitor.h"
#include "wifi_client.h"
#include "carrier_io.h"
#include "jsoncpp/jsonparse.h"
#include <dirent.h>
#include <iostream>
#include <fstream>

#define HIS_PATH_SEND_INTERVAL (20 * 60 * 1000) // 历史路径发送间隔(20分钟)
#define MUSIC_PATH  "/userdata/user_cfg/music"
#define TMP_MUSIC_PATH "/tmp/music"
#define TMP_MUSIC_DOWNLOAD_PATH "/tmp/mowpack_tmp/voice_pack_tmp"
#define DEVICE_TEXT_LOG_FILE_PATH   "/mnt/mp_data/logs"
#define MAX_TXT_LOG_SIZE        (2 * 1024 * 1024)       // 当前大文件发送总是失败
#define MAX_TXT_LOG_NUM         5                       // 文本日志数量
#ifndef CLOSED_LOOP_FILE_DIR
#define CLOSED_LOOP_FILE_DIR    "/mnt/mp_data/closed_loops"
#define CLOSED_LOOP_FILE_SIZE   (4 * 1024 * 1024)       // 4M文件发送时间在25秒左右
#define CLOSED_LOOP_FILE_NUM    5
#define CLOSED_LOOP_FILE_NAME   "/userdata/mp_data/closed_loops/file_name"
#define CLOSED_LOOP_FILE1 "/userdata/mp_data/closed_loops/closed_loop_data1.drc"
#define CLOSED_LOOP_FILE2 "/userdata/mp_data/closed_loops/closed_loop_data2.drc"
#endif
#define SYSTEM_VERSION_FILE "/data/mowpack/bin/version.txt"
static bool ota_running = false;
static bool MapUpdateFlag = false;
static bool PoseUpdateFlag = false;

static bool CleanMapPathFlag = 0;
static bool AppointmentChangeFlag = 0;
static bool EnableUploadPath = false;
static bool g_runing = true;
std::thread ota_upgrade_thread;
std::mutex log_mutex;
bool ota_upgrade_threadstatus = false;
const EV_ID iot_events_list[] = {
    EV_WIFI_CONFIG_RESET,          // 重置WiFi
    EV_WIFI_STA_CONNECTED_SUCCESS, // WIFI 连接路由器成功
    EV_WIFI_STA_CONNECTING,        // WIFI 连接路由器中
    EV_WIFI_STA_CONNECTED_FAIL,    // WIFI 连接路由器失败
    EV_WIFI_STA_DISCONNECTED,      // WIFI 路由器连接断开
    EV_WIFI_AP_CREATE_SUCCESS,     // WIFI AP设置成功
    EV_WIFI_CONFIG_SUCCESS,        // 配网成功
    EV_WIFI_CONFIG_BEGIN,          // 配网时APP给机器下发参数
    EV_BT_CONNECTED,               // 蓝牙已连接
    EV_BT_CONNECTING,              // 蓝牙连接中
    EV_BT_DISCONNECTED,            // 蓝牙已断开
    EV_BT_DISTRIBUTION_NETWORK,    // 蓝牙请求配网
    EV_BT_USER_ID,                 // 蓝牙用户ID
    EV_BT_USER_DATA,               // 蓝牙配网传递用户数据
    EV_4G_CONNECTED,               // 4G已连接
    EV_4G_DISCONNECTED,            // 4G已断开
    EV_GPS_CONNECTED,              // GPS已连接
    EV_GPS_DISCONNECTED,           // GPS已断开
    EV_TIMER_NET_TIME_UPDATE,      // 网络时间更新

    EV_LOCATION_PATH_UPDATA,
    EV_MAP_IOT_UPLOAD,
    EV_MS_UPDATA,

    EV_BREAKPOINT_POS_DATA_UPLOAD,

    EV_FIRMWARE_UPGRADE_START,
    EV_FIRMWARE_UPGRADE_DONE,
    EV_FIRMWARE_UPGRADE_FAIL,
    EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL,
    EV_SEND_ERRORSTR,
    EV_ERROR_CLEARCODE,
    EV_CHARGER_LOCATION,
    EV_CHARGE_OK_RESUME_MOW,

    EV_USER_SHUTDOWN,
    EV_SYSTEM_SHUTDOWN,
    EV_FACTORY_RESET_SUCCESS,
    EV_WIFI_STA_DISCONNECTED,
    EV_CHARGING,
    EV_BATTERY_FULL,
    EV_LOW_BATTERY_FIND_CHARGER,
    EV_MOW_START,
    EV_MOW_PAUSED,
    EV_MOW_RESUME,
    EV_MOW_END,
    EV_POINT_MOW_START,
    EV_AREA_MOW_START,
    EV_SCHEDULE_MOW_START,
    EV_SCHEDULE_AREA_MOW_START,
    EV_FIRMWARE_UPGRADE_DONE,
    EV_FIRMWARE_UPGRADE_NO_CONDITION,
    EV_RAIN,
    EV_OTA_FIRMWARE_START,
    EV_FIRMWARE_UPGRADE_DOWNLOAD_SUCCESS,
    EV_LOW_BATTERY_FIND_CHARGER,
    EV_LOW_BAT_POWEROFF,
    EV_BATTERY_POWER_CHANGE,
    EV_RAIN_END,
    EV_TRY_POWEROFF_ON_CHARGER,
    EV_TOO_LOW_BATTERY_TO_MOW,
    EV_FACTORY_RESET_START,
    EV_ERROR_SAFETY,
    EV_RECORD_REMOTE_CONTROL_PATH_DONE,
    EV_START_RECORD_REMOTE_CONTROL_PATH,
    EV_BACK_TO_CHARGER_START,
    EV_REQ_SAVE_CLEAN_RECORD,
    EV_SET_TIMETACTICS_CHANGE,
    EV_ANTI_LOSS_POSE_UPDATE,                   // mptask防丢坐标更新
    EV_CLEAN_NAVIMAP_DONE,                      // 地图删除完成
    EV_UI_START,                                // UI启动
};
static Pose3D CurrentPose;
BaseIot *iot  = NULL;
WifiClient *wifi_client  = NULL;
typedef enum {
    STATE_IOT_BIND = 0,
    STATE_IOT_CONNECT_MQTT,
    STATE_IOT_RUN,
    STATE_IOT_ERROR,
    STATE_IOT_MAX,
} iotState;

typedef struct {
    iotState nextState[STATE_IOT_MAX];              // 数组：状态
    void (*action[STATE_IOT_MAX])(BaseIot *iot);    // 数组：函数指针
} iot_FSMTable;
typedef enum {
    REMOTE_BUILD_MAP_INIT = 0,          // 初始化 app->robot
    REMOTE_BUILD_MAP_START,             // 遥控建图开始 robot->app
    REMOTE_BUILD_MAP_PROCESS,           // 遥控建图过程中 app->robot
    REMOTE_BUILD_MAP_SUBGRAPH_COMPLETE, // 遥控建图子图完成 robot->app
    REMOTE_BUILD_MAP_CONTINUE,          // 遥控建图继续 app->robot
    REMOTE_BUILD_MAP_PAUSE,             // 遥控建图暂停 app->robot/robot->app
    REMOTE_BUILD_MAP_STOP,              // 遥控建图结束 app->robot
    REMOTE_BUILD_MAP_DONE,              // 遥控建图完成 app->robot
    REMOTE_BUILD_MAP_ACC,               // ACC自动建图
} ControlMapStatus;
const char *buildmap_srings[] = {"build_map_init", "build_map_start", "build_map_process", "build_map_sub_complete", "build_map_continue", "build_map_pause", "build_map_stop", "build_map_done", "build_map_acc"};
typedef struct {
    iotState iot_state;
    uint8_t is_wifi_sta_success;       // wifi_sta状态成功
    uint8_t is_wifi_ap_success;        // wifi_softap成功
    uint8_t is_bt_connect;             // 蓝牙连接
    uint8_t is_get_user_id;            // 是否获取用户id
    uint8_t is_mqtt_init;              // mqtt初始化
    uint8_t is_connect_mqtt;           // 是否连接mqtt
    uint8_t bind_times;                // 蓝牙重连次数
    int32_t user_id;                   // 用户的id
    uint8_t ms_state;                  // 状态机
    uint8_t last_ms_state;             // 上个状态机
    uint8_t err_code;                  // 错误码
    uint8_t last_err_code;             // 上一个错误码
    uint8_t event_code;                // 事件码
    uint8_t last_event_code;           // 上一个事件码
    uint8_t pin_change_code;           // pin码修改的值
    uint32_t connect_count;            // mqtt重连次数
    uint8_t upgrade;                   // ota标志位
    uint8_t switch_rain_change;        // 雨量开关标志位
    uint8_t cur_path_id;               // 当前的路径类型
    uint8_t regular_mow;               // 是否有预约割草动作
    uint8_t need_send_his_path;        // 需要发送历史路径
    uint8_t need_send_map;             // 需要发送地图
    uint8_t break_point_update_flag;   // 是否有断点数据更新
    uint8_t new_mow_task;              // 为了割完草重启后app获取地图路径，不清路径地图
    uint8_t need_restart;              // 割草任务完成需要重启
    uint32_t need_restart_time;        // 记录需要重启间隔时间
    uint8_t need_upload_log;           // 需要上传log
    uint8_t noneed_send_coredump;      // 不需要上传coredump
    uint8_t send_pin_correct;          // pin码解锁成功
    uint8_t upgrade_success_needclear; // 上一次升级成功标志位
    uint32_t upgrade_success_time;     // 上一次升级成功时间
    uint8_t is_ble_direct_connect;     // 蓝牙直连
    uint8_t noneed_send_evtrack;       // 不需要上传evtrack
    uint8_t push_notification;         // 消息推送更新
    uint8_t need_send_mowrec;
} s_state_t;
s_state_t st_state;
typedef struct {
    uint8_t ble_is_connected; // 蓝牙连接状态
    uint8_t last_ble_state;
    uint8_t rainer_ctl;       // 雨水传感器开关
    uint8_t breakpoint_state; // 断点状态
    char mod_str_save[20];
    char ota_state_string[16];      // "","donwloading","success","failed"
    char ui_board_fw_ver[16];       // uiboard版本号
    char motor_board_fw_ver[16];    // mainborad版本号
    char charge_station_fw_ver[16]; // charge_sta版本号
    char pos_board_fw_ver[16];      // charge_sta版本号
    char sta_ip_addr[16];           //  sta_ip_addr
    char ota_version[16];           // ota下发指令的版本号
    char url[100];
    char pin_code[4];         // pin码
    uint32_t cut_height;      // 刀盘高度
    uint32_t last_cut_height; // 上一个刀盘高度
    uint32_t batt_level;      // 电量
    uint32_t mowing_time;     // 割草时间
    uint32_t map_update_time; // 地图更新时间戳
    uint32_t app_heart_time;  // App心跳时间戳
    uint32_t app_list_time;   // 当前app在选择机器界面，需要发送电量、mode、wifi信号
    uint32_t err_code;        // 错误号
    uint32_t event_code;      // 事件码
    uint32_t update_his_path; // 历史路径更新时间戳，通知APP去S3拿路径
    uint16_t mowing_area;     // 割草进度
    uint32_t mow_delay_time;  // 延时割草配置时间
    uint32_t mow_task_cnt;   // 累计割草任务次数
    uint32_t pin_correct;    // pin码解锁成功
    uint32_t rainer_effect;  // 雨水感应生效，app需要弹窗
    uint32_t safety_trigger; // 安规触发，提醒app需要告诉客户人工干预
    uint32_t last_mow_done;  // 上一次割草结束的原因，0：任务开始清零，1：正常结束，2：异常结束；
    uint32_t mow_direction;  // 割草方向
} s_pro_t;
 s_pro_t st_property;
const EV_ID EventCodeList[] = {
    EV_USER_SHUTDOWN,
    EV_SYSTEM_SHUTDOWN,
    EV_FACTORY_RESET_SUCCESS,
    EV_WIFI_STA_DISCONNECTED,
    EV_CHARGING,
    EV_BATTERY_FULL,
    EV_LOW_BATTERY_FIND_CHARGER,
    EV_MOW_PAUSED,
    EV_MOW_RESUME,
    EV_MOW_END,
    EV_POINT_MOW_START,
    EV_AREA_MOW_START,
    EV_SCHEDULE_MOW_START,
    EV_SCHEDULE_AREA_MOW_START,
    EV_BACK_TO_CHARGER_START,
    EV_BACK_TO_CHARGER_PAUSED,
    EV_BACK_TO_CHARGER_RESUME,
    EV_FIRMWARE_UPGRADE_DONE,
    EV_FIRMWARE_UPGRADE_NO_CONDITION,
    EV_RAIN,
};

static char IpAddress[16] = "";
static ValueMonitor<int32_t> user_id = 0, err_code = 0, event_code = 0, pin_code = 0, rain_switch = 0, rain_continue_time = 0, anti_loss_switch = 0, log_switch = 0, 
    indoor_switch = 0, mowing_time = 0, mowing_area = 0, delete_map_flag = 0;
static ValueMonitor<MowStatus> current_mow_status = MS_IDLE;
static ValueMonitor<ControlMapStatus> remote_build_map_status = REMOTE_BUILD_MAP_INIT;
static ValueMonitor<bool> ble_connected_flag = false, wifi_connected_flag = false, break_point_update_flag = false, connected_4G_flag = false, connected_rTK_flag = false, mow_regular_flag = false, 
    param_set_flag = false, area_flag = false, robot_pose_flag = false, send_all_props_flag = false, map_name_flag = false, path_name_flag = false, record_name_flag = false,
    need_send_log = false, need_send_image = false, anti_loss_flag = false;
static ValueMonitor<uint8_t> volume = 0, music_package = 0;
char map_file_name[128] = {0};
char path_file_name[128] = {0};
char record_file_name[128] = {0};

char log_file_path[256] = {0};
char log_file_name[128] = {0};
uint8_t *frame_buffer_{NULL};
ShmMpmcFrame::Frame log_frame_;
ShmMpmcFrame log_consumer_(SHM_SYSTEM_LOG_FILE, SHM_SYSTEM_LOG_SIZE);
int32_t txt_cur_size_ = 0;
int txt_log_nums = 0;
int cl_file_name = 0;
char cl_cur_file_path[128] = {0};
int last_file_name = 0;
char image_file_name[128] = {0};

SharedMemory *shm_closed_loop_ptr_; // 数据闭环
uint8_t *closed_loop_data_;
char cl_drc_name[128] = {0};
char cl_drc_path[256] = {0};
int32_t cl_cur_size = 0;
int cl_drc_nums = 0;

static int32_t OtaProgress = 0;

static ShmMod shm_mod;
static EventBus evb;
static ShmCfg mp_cfg;
static std::thread mIotLoopThread;
static bool mIotLoopThreadRunning = false;

const char *ModeStrings[] = {"idle", "pause", "charge", "sleep", "ota", "position", "globalmowing",
                             "zonemowing", "pointmowing", "mapping", "backtodock", "resume_point",
                             "shutdown", "remotectrl", "factory"};

void IotJsonInit() {
    // Iot影子属性初始化函数
    char system_version[128] = {0};
    FileUtils::ReadBinaryFile(SYSTEM_VERSION_FILE, system_version, sizeof(system_version));
    std::string ver(system_version);
    size_t pos = ver.find('_');
    if (pos != std::string::npos) {
        std::string version_number = ver.substr(0, pos);
        memset(system_version, 0, sizeof(system_version));
        snprintf(system_version, sizeof(system_version), version_number.c_str());
    }
    ModInfoFb main_board_info;
    ModInfoFb exten_board_info;
    ModRTKbase_heartbeat_data_st rtk_base;
    shm_mod.GetModByID(MOD_ID_INFO_FB, &main_board_info);
    shm_mod.GetModByID(MOD_ID_SENSOR_BOARD_INFO_FB, &exten_board_info);
    shm_mod.GetModByID(MOD_ID_RTK_HEARTBEAT_FB, &rtk_base);
    BASECOMPONENT->Set("/state/reported/fw_version/system_version/", system_version);
    BASECOMPONENT->Set("/state/reported/fw_version/main_board/", main_board_info.sw_board_ver);
    BASECOMPONENT->Set("/state/reported/fw_version/exten_board/", exten_board_info.sw_board_ver);
    BASECOMPONENT->Set("/state/reported/fw_version/rtk_base/", rtk_base.version);
    LOGD("system_version:%s, main_board:%x, exten_board:%x, rtk_base:%x", system_version,main_board_info.sw_board_ver,exten_board_info.sw_board_ver,rtk_base.version);
    ModBatteryFb bat;
    shm_mod.GetModByID(MOD_ID_BATTERY_FB, &bat);
    BASECOMPONENT->Set("/state/reported/elec/", bat.real_battery_level);
    ModUIBoardStatusFb mow_status;
    shm_mod.GetModByID(MOD_ID_UI_BOARD_STATUS_FB, &mow_status);
    current_mow_status = (MowStatus)mow_status.MowerStatus;
    BASECOMPONENT->Set("/state/reported/mode/", ModeStrings[current_mow_status]);
    LOGI("%d %s", mow_status.MowerStatus, ModeStrings[current_mow_status]);
    BASECOMPONENT->Set("/state/reported/sn/", iot->GetSn().c_str());
    BASECOMPONENT->Set("/state/reported/param_set/cutter_height/", mp_cfg.GetInt("cutter_height", 50));
    BASECOMPONENT->Set("/state/reported/param_set/mow_count/", mp_cfg.GetInt("mow_count", 1));
    BASECOMPONENT->Set("/state/reported/param_set/mow_mode/", mp_cfg.GetInt("mow_mode", 0));
    BASECOMPONENT->Set("/state/reported/rain_switch/", mp_cfg.GetInt("rain_switch", 0));
    BASECOMPONENT->Set("/state/reported/rain_continue_time/", mp_cfg.GetInt("rain_continue_time", 10800));
    LOGD("rain_switch:%d, rain_continue_time:%d", mp_cfg.GetInt("rain_switch", 0), mp_cfg.GetInt("rain_continue_time", 10800));
    mp_cfg.GetString("map_file_name", "");
    mp_cfg.GetString("path_file_name", "");
    BASECOMPONENT->Set("/state/reported/map_file_name/", map_file_name);
    BASECOMPONENT->Set("/state/reported/path_file_name/", path_file_name);
    int len = 0;
    std::vector<char> buffer;
    if (FileUtils::FileExist(TIMING_CONFIG) == true) {
        len = FileUtils::GetFileSize(TIMING_CONFIG);
        buffer.resize(len);
        FileUtils::ReadBinaryFile(TIMING_CONFIG, (char *)(buffer.data()), len);
        cJSON *root = cJSON_Parse(buffer.data());
        if (root != nullptr) {
            BASECOMPONENT->Set("/state/reported/", "appointment", root);
            LOGI("current_appointment:\n%s\n", (char *)buffer.data());
        }
    }
    if (FileUtils::FileExist(AREA_SETTING) == true) {
        len = FileUtils::GetFileSize(AREA_SETTING);
        buffer.resize(len);
        FileUtils::ReadBinaryFile(AREA_SETTING, (char *)(buffer.data()), len);
        cJSON *root = cJSON_Parse(buffer.data());
        if (root != nullptr) {
            BASECOMPONENT->Set("/state/reported/", "appointment", root);
            LOGI("current_area:\n%s\n", (char *)buffer.data());
        }
    }
}

void GetMapData(const uint8_t **map_ptr, int32_t *map_len) {
    *map_ptr = NULL;
    *map_len = 0;
}

void GetTotalPathData(const uint8_t **path_ptr, int32_t *path_len) {
    *path_ptr = NULL;
    *path_len = 0;
}
void UpdateIotData(BaseIot *iot);
int32_t IotControlCallBack(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len);
void iot_bind(BaseIot *iot) {
    LOGD("is_sta_success:%d,is_bt_connect:%d,is_wifi_ap_success:%d", st_state.is_wifi_sta_success, st_state.is_bt_connect, st_state.is_wifi_ap_success);
    int32_t send_ret = -1;
    BASECOMPONENT->SetSn(iot->GetSn());
    if (st_state.is_wifi_sta_success) {
        // 非蓝牙配网
        if (!st_state.is_bt_connect) {
            if (st_state.is_mqtt_init) {
                st_state.iot_state = STATE_IOT_RUN;
            } else {
                st_state.iot_state = STATE_IOT_CONNECT_MQTT;
            }
        } else {
            // 获取到user id
            if (st_state.is_get_user_id) { // todo，修改蓝牙配网失败的bug
                std::string sn = iot->GetSn();
                send_ret = iot->BindServer(sn.c_str(), st_state.user_id);
                if (send_ret != -1) {
                    if (st_state.is_mqtt_init) {
                        st_state.iot_state = STATE_IOT_RUN;
                    } else {
                        st_state.iot_state = STATE_IOT_CONNECT_MQTT;
                    }
                    BLE_CLIENT->SendConnectSrting(send_ret, "sn",sn.c_str());
                    //bt_wifi_cfg = 1;
                    st_state.is_bt_connect = false;
                    st_state.is_get_user_id = false;
                    LOGI("http post userid success\n");
                    evb.SendEvent(EV_WIFI_CONFIG_SUCCESS);
                } else {
                    if (++st_state.bind_times >= 3) {
                        st_state.bind_times = 0;
                        st_state.iot_state = STATE_IOT_RUN;
                        BLE_CLIENT->SendConnectSrting(send_ret, "sn", sn.c_str());
                        LOGI("send_ret :%d\n", send_ret);
                        st_state.is_bt_connect = false;
                        st_state.is_get_user_id = false;
                        LOGI("http post userid fail\n");
                    }
                }
            }
        }
    } else if (st_state.is_wifi_ap_success) {
        if (st_state.is_bt_connect) {
            send_ret = 100;
            std::string sn = "c202306080000001";
            BLE_CLIENT->SendConnectSrting(send_ret, "sn", sn.c_str());
            LOGI("http post userid fail\n");
            st_state.is_bt_connect = false;
            st_state.is_get_user_id = false;
        }
        st_state.iot_state = STATE_IOT_RUN;
    } else if (st_state.is_ble_direct_connect) {
        st_state.iot_state = STATE_IOT_RUN;
    }
}
void iot_loop(BaseIot *iot) {
    pthread_setname_np(pthread_self(), "iot_loop");
    while (mIotLoopThreadRunning) {
        iot->IotLoop();
        sleep(1);
    }
}
void iot_mqtt_connect(BaseIot *iot) {
    iot->Start();
    st_state.is_mqtt_init = true;
    st_state.iot_state = STATE_IOT_RUN;
    LOGI("run iot mqtt init.\n");
    if (mIotLoopThreadRunning != true) {
        mIotLoopThread = std::thread(iot_loop, iot);
        mIotLoopThreadRunning = true;
    }
}

void iot_run(BaseIot *iot){
    UpdateIotData(iot);
    // 单独开个线程跑iot->IotLoop();这里有些蓝牙直连的逻辑
}
void iot_error(BaseIot *iot) {
}

struct ControlAction {
    const char *cmd;
    int32_t event_id;
    int32_t (*action)(ControlAction *action, const char *cmd_data, int32_t cmd_len);
};
int32_t SendEventOnly(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    if (action->event_id > 0) evb.SendEvent(action->event_id);
    return 1;
}
int32_t SendEventAndRData(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    LOGI("cmd_data:\n%s\ncmd_len:%d", cmd_data, cmd_len);
    if (action->event_id > 0) evb.SendEvent(action->event_id,(const char*)cmd_data,cmd_len);
    return 1;
}
int32_t CheckPinAndSend(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    ShmCfg shm_cfg;
    static uint8_t connect_time = 0;
    int32_t pin_raw = shm_cfg.GetInt("pin_code",0000);
    int32_t pin_rec = atoi(cmd_data);
    LOGI("pin_raw:%ld,pin_rec:%ld,rec:%s,", pin_raw,pin_rec, cmd_data);

    if (pin_raw == pin_rec) {
        return 1;
    } else {
        connect_time++;
        if(connect_time >=3){ // 连接三次失败直接断开连接，重新广播
           // BLE_CLIENT->SlaveDisconnect();
            connect_time = 0;
        }
        return -1;
    }
}
int32_t Distribution_Network(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    evb.SendEvent(EV_BT_DISTRIBUTION_NETWORK);
    cJSON *root = cJSON_Parse(cmd_data);
    if (root == NULL) return -1;
    cJSON *ssid_item = cJSON_GetObjectItemCaseSensitive(root, "ssid");
    cJSON *password_item = cJSON_GetObjectItemCaseSensitive(root, "password");
    cJSON *user_id_item = cJSON_GetObjectItemCaseSensitive(root, "user_id");
    if (!ssid_item || !password_item || !user_id_item) {
        LOGE("SSID or password not found in data object");
        cJSON_Delete(root);
        return -1;
    }

    const char *ssid = ssid_item->valuestring;
    const char *password = password_item->valuestring;
    int32_t user_id = user_id_item->valueint;
    if (user_id) {
        evb.SendEvent(EV_BT_USER_ID, (uint8_t *)&user_id, sizeof(int32_t));
    }
    WIFICONFIG->Connect2Sta(ssid, password);
    // 构建并执行命令
    char command[256];
    snprintf(command, sizeof(command), "/data/bin/wifi_config -m sta -s %s -p %s", ssid, password);
    LOGD("Executing command:%s", command);
    cJSON_Delete(root);
    return 0;
}
int32_t ControlChassis(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    cJSON *root = cJSON_Parse(cmd_data);
    if (root == NULL) return -1;

    cJSON *line_velocity_item = cJSON_GetObjectItemCaseSensitive(root, "line_velocity");
    cJSON *angular_velocity_item = cJSON_GetObjectItemCaseSensitive(root, "angular_velocity");
    if ( !line_velocity_item || !angular_velocity_item) {
        LOGE("speed error");
        cJSON_Delete(root);
        return -1;
    }
 
    int32_t line_velocity = line_velocity_item->valueint;
    int32_t angular_velocity = angular_velocity_item->valueint;
 
    LOGI("v:%d,w:%d\n", line_velocity, angular_velocity);
    ModChassisCtl speed_ctrl;
    speed_ctrl.mode = 2;
    speed_ctrl.line_velocity = line_velocity;
    speed_ctrl.angular_velocity = angular_velocity;
    speed_ctrl.Vacc = 0;
    speed_ctrl.Wacc = 0;
    shm_mod.SetModByID(MOD_ID_CHASSIS_CTL, &speed_ctrl);
    cJSON_Delete(root);
    return 0;
}

int32_t OTAProgress(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    if (ota_running == true) {
        LOGI("ota is upgrading don`t double ota");
        return 1;
    }
    cJSON *root = cJSON_Parse(cmd_data);
    if (root == NULL) return -1;
    cJSON *url_item         = cJSON_GetObjectItemCaseSensitive(root, "url");
    cJSON *category_item    = cJSON_GetObjectItemCaseSensitive(root, "category");
    cJSON *version_item     = cJSON_GetObjectItemCaseSensitive(root, "version");
    cJSON *md5_item         = cJSON_GetObjectItemCaseSensitive(root, "md5");
    if (!url_item || !version_item || !category_item || !md5_item) {
        LOGE("data error");
        cJSON_Delete(root);
        return -1;
    }
    char* ota_url       = url_item->valuestring;
    char *md5_str       = md5_item->valuestring;
    char *category_str  = category_item->valuestring;
    iot->HandleFile((const char *)ota_url, (const char *)category_str, METHOD_GET, (const uint8_t *)md5_str, strlen(md5_str));
    if (strcmp(category_str, "firmware") == 0) {
        BASECOMPONENT->Set("/state/reported/ota_status/ota_state/", "wait_download");
        BASECOMPONENT->Set("/state/reported/ota_status/ota_progress/", 0);
        BASECOMPONENT->Set("/state/reported/ota_status/ota_time_estimate/", 0);
        BASECOMPONENT->Set("/state/reported/ota_status/ota_start_time/", 0);
        BASECOMPONENT->Set("/state/reported/ota_status/ota_data_len/", 0);
        Json::Value update_mode_json;
        update_mode_json["update_mode"] = "wait_download";
        LOGD("ota status:%s", update_mode_json.toStyledString().c_str());
        // mptask将状态置为ota
        ota_running = true;
        evb.SendEvent(EV_OTA_FIRMWARE_START, (const char *)update_mode_json.toStyledString().c_str(), update_mode_json.toStyledString().size());
    }
    SleepMs(1000); //参数传入到要下载的url后再删除root
    cJSON_Delete(root);
    return 1;
}

void OtaUpgradeThread() {
    while (ota_upgrade_threadstatus) {
        ModOtaProgressFb ota_upgrade_progress;
        shm_mod.GetModByID(MOD_ID_OTA_PROGRESS_FB, &ota_upgrade_progress);
        BASECOMPONENT->Set("/state/reported/ota_status/ota_state/", "upgrading");
        BASECOMPONENT->Set("/state/reported/ota_status/ota_progress/", ota_upgrade_progress.total_progress);
        SleepMs(100);
    }
}

int32_t MowPointCtl(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    LOGD("\n%s\n", cmd_data);
    Json::Reader reader;
    Json::Value root;
    if (!reader.parse(cmd_data, root)) {    // 解析 JSON 字符串
        LOGE("Failed to parse JSON:\n%s\n", cmd_data);
        return -1;
    }
    if (root.isMember("x") && root.isMember("y")) {
        Json::Value mow_pont;
        mow_pont["x"] = root["x"].asInt(); // 设置区域标识
        mow_pont["y"] = root["y"].asInt();
        // 将 JSON 对象转换为字符串并输出
        LOGI("mow_point:%s\n", mow_pont.toStyledString().c_str());
        evb.SendEvent(action->event_id, (const char *)mow_pont.toStyledString().c_str(), mow_pont.toStyledString().size());
    }

    return 1;
}

int32_t ApControlMapping(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    // 解析 JSON 字符串
    Json::Reader reader;
    Json::Value root;
    if (!reader.parse(cmd_data, root)) {
        LOGE("Failed to parse JSON: \n");
        return -1;
    }
    // 提取 state 字段
    if (root.isMember("state") && root.isMember("speed_v") && root.isMember("speed_w") && root.isMember("timestamp")) {
        // 输出 state 字段的值
        LOGI("State:%s\t", root["state"].asString().c_str());
        LOGI("speed_v:%d\t", root["speed_v"].asInt());
        LOGI("speed_w:%d\t", root["speed_w"].asInt());
        LOGI("timestamp:%d\n", root["timestamp"].asInt());
        BASECOMPONENT->Set("/state/reported/ctl_mapping/state/", root["state"].asString().c_str());
        BASECOMPONENT->Set("/state/reported/ctl_mapping/speed_v/", root["speed_v"].asInt());
        BASECOMPONENT->Set("/state/reported/ctl_mapping/speed_w/", root["speed_w"].asInt());
        BASECOMPONENT->Set("/state/reported/ctl_mapping/timestamp/", root["timestamp"].asInt());
        if (root["state"].asString() == buildmap_srings[REMOTE_BUILD_MAP_INIT]) {
            Json::Value root;
            Json::Value state;
            Json::Value reported;
            Json::Value data;
            // 设置字段值
            reported["cmd"]     = "ctl_mapping";
            reported["state"]   = 1;
            data["state"]       = buildmap_srings[REMOTE_BUILD_MAP_INIT];
            data["ssid"]        = WIFICONFIG->GetApSsid();
            data["password"]    = WIFICONFIG->GetApPwd();
            reported["data"]    = data;         // 将data对象添加到reported中
            state["reported"]   = reported;     // 将reported对象添加到state中
            root["state"]       = state;        // 将state对象添加到root中
            if (wifi_client->Start() == true) {  // 遥控建图配置成ap模式
                WIFICONFIG->ResetWifi();
            }
            evb.SendEvent(EV_START_REMOTE_CTRL_BUILD_MAP);
            evb.SendEvent(EV_WIFI_STA_DISCONNECTED);
            BLE_CLIENT->SendData((char*)root.toStyledString().c_str(), root.toStyledString().size());
            return 1;
        } else if (root["state"].asString() == buildmap_srings[REMOTE_BUILD_MAP_PROCESS]) {
            static bool send_once = false;
            if (!send_once) {
                remote_build_map_status = REMOTE_BUILD_MAP_PROCESS;
                send_once = true;
            }
            Json::Value speed;
            speed["speed_v"] = root["speed_v"].asInt();
            speed["speed_w"] = root["speed_w"].asInt();
            // printf("send_speed:%s", (const char *)speed.toStyledString().c_str());
            evb.SendEvent(EV_REMOTE_CTRL, (const char *)speed.toStyledString().c_str(), speed.toStyledString().size());
            LOGI("process control mapping\n");
        } else if (root["state"].asString() == buildmap_srings[REMOTE_BUILD_MAP_CONTINUE]) {
            remote_build_map_status = REMOTE_BUILD_MAP_CONTINUE;
            evb.SendEvent(EV_START_REMOTE_CTRL_BUILD_MAP);
            LOGI("continue control mapping\n");
        } else if (root["state"].asString() == buildmap_srings[REMOTE_BUILD_MAP_STOP]) {
            wifi_client->Stop();
            WIFICONFIG->Connect2Sta();
            Json::Value root;
            Json::Value state;
            Json::Value reported;
            Json::Value data;
            // 设置字段值
            reported["cmd"]     = "ctl_mapping";
            reported["state"]   = 1;
            data["state"]       = buildmap_srings[REMOTE_BUILD_MAP_STOP];
            reported["data"]    = data;         // 将data对象添加到reported中
            state["reported"]   = reported;     // 将reported对象添加到state中
            root["state"]       = state;        // 将state对象添加到root中
            BLE_CLIENT->SendData((char*)root.toStyledString().c_str(), root.toStyledString().size());
            remote_build_map_status = REMOTE_BUILD_MAP_STOP;
            evb.SendEvent(EV_STOP_REMOTE_CTRL_BUILD_MAP);
            LOGI("stop control mapping\n");
        } else if (root["state"].asString() == buildmap_srings[REMOTE_BUILD_MAP_DONE]) {
            wifi_client->Stop();
            WIFICONFIG->Connect2Sta();
            Json::Value root;
            Json::Value state;
            Json::Value reported;
            Json::Value data;
            // 设置字段值
            reported["cmd"]     = "ctl_mapping";
            reported["state"]   = 1;
            data["state"]       = buildmap_srings[REMOTE_BUILD_MAP_DONE];
            reported["data"]    = data;
            state["reported"]   = reported;
            root["state"]       = state;
            BLE_CLIENT->SendData((char*)root.toStyledString().c_str(), root.toStyledString().size());
            remote_build_map_status = REMOTE_BUILD_MAP_DONE;
            evb.SendEvent(EV_START_FIND_CHARGE_CMD);
            LOGI("finish control mapping\n");
        } else if (root["state"].asString() == buildmap_srings[REMOTE_BUILD_MAP_ACC]) {
            Json::Value root;
            Json::Value state;
            Json::Value reported;
            Json::Value data;
            // 设置字段值
            reported["cmd"]     = "ctl_mapping";
            reported["state"]   = 1;
            data["state"]       = buildmap_srings[REMOTE_BUILD_MAP_ACC];
            data["ssid"]        = WIFICONFIG->GetApSsid();
            data["password"]    = WIFICONFIG->GetApPwd();
            reported["data"]    = data;         // 将data对象添加到reported中
            state["reported"]   = reported;     // 将reported对象添加到state中
            root["state"]       = state;        // 将state对象添加到root中
            if (wifi_client->Start() == true) {
                WIFICONFIG->ResetWifi();
            }
            evb.SendEvent(EV_APP_START_ACC_MAP);
            remote_build_map_status = REMOTE_BUILD_MAP_ACC;
            BLE_CLIENT->SendData((char*)root.toStyledString().c_str(), root.toStyledString().size());
            LOGI("app start acc mapping\n");
            return 1;
        }
    } else {
        LOGE("ctl_mapping data error\n");
    }

    return -1;
}

int32_t SetVoice(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    // 语音相关设置，支持音量调节和语音切换
    Json::Value data;
    JsoncppParseRead::ReadStringToJson(cmd_data, data);
    if (data.isMember("volume") && data["volume"].isInt()) {
        volume = data["volume"].asInt();
    }
    evb.SendEvent(EV_VOLUME_CTRL, &volume, sizeof(volume));
    if (data.isMember("music_package") && data["music_package"].isInt()) {
        music_package = data["music_package"].asInt();
    }
    // 1.获取预签名URL MD5
    const char *ota_url = nullptr;
    if (data.isMember("music_url") && data["music_url"].isString()) {
        ota_url = data["music_url"].asString().c_str();
    }
    const char *md5_str = nullptr;
    if (data.isMember("music_md5") && data["music_md5"].isString()) {
        md5_str = data["music_md5"].asString().c_str();
    }
    const char *category_str = nullptr;
    if (data.isMember("category") && data["category"].isString()) {
        category_str = data["category"].asString().c_str();
    }

    if (ota_url == nullptr || md5_str == nullptr || category_str == nullptr) {
        LOGE("data error, set voice fail");
        return -1;
    }
    LOGI("app set volume %d, music_package:%d, ota_url:%s, md5_str:%s, category_str:%s", volume, music_package, ota_url, md5_str, category_str);

    // 2.使用预签名URL下载语音包
    if (iot->HandleFile((const char *)ota_url, (const char *)category_str, METHOD_GET, (const uint8_t *)md5_str, strlen(md5_str)) != DOWNLOAD_SUCCESS) {
        LOGE("down load music package fail");
        return -1;
    }

    // 3. 删除旧缓冲文件
    DIR *dir = opendir(MUSIC_PATH);
    if (dir == NULL) {
        LOGE("%s open fail");
        return -1;
    }
    struct dirent *entry;
    char file_name[512] = {0};
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        // 检查文件名是否以 "girl" 或 "boy" 开头
        if (strncmp(entry->d_name, "girl", 4) || strncmp(entry->d_name, "boy", 3)) {
            snprintf(file_name, sizeof(file_name), "%s/%s", MUSIC_PATH, entry->d_name);
            LOGD("file_name:%s, file_name:%s", entry->d_name, file_name);
            FileUtils::RemoveFile(file_name);
            break;
        }
    }
    closedir(dir);
    FileUtils::RemoveAllFile(TMP_MUSIC_PATH);
    
    // 4.更新语音包
    char command[512] = {0};
    snprintf(command, sizeof(command), "mv %s/* %s", TMP_MUSIC_DOWNLOAD_PATH, MUSIC_PATH);
    system(command);
    memset(command, 0, sizeof(command));
    dir = opendir(MUSIC_PATH);
    if (dir == NULL) {
        LOGE("%s open fail");
        return -1;
    }
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        if (strncmp(entry->d_name, "girl", 4) || strncmp(entry->d_name, "boy", 3)) {
            snprintf(file_name, sizeof(file_name), entry->d_name);
            LOGD("file_name:%s", file_name);
        }
    }
    closedir(dir);
    snprintf(command, sizeof(command), "tar -zxf %s/%s -C %s", MUSIC_PATH, file_name, TMP_MUSIC_PATH);
    system(command);
    memset(command, 0, sizeof(command));
    snprintf(command, sizeof(command), "cp %s/Q001.mp3 -C %s", TMP_MUSIC_PATH, TMP_MUSIC_PATH);
    return 1;
}

int32_t AreaSet(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    // app更新区域信息，全量下发 划区 + 禁区
    if (FileUtils::FileExist(AREA_SETTING) == true) {
        if (FileUtils::RemoveFile(AREA_SETTING) == false) {
            LOGE("remove %s fail", AREA_SETTING);
            return 0;
        }
    }
    if (FileUtils::CreateEmptyFile(AREA_SETTING) == false) {
        LOGE("create %s fail", AREA_SETTING);
        return 0;
    }

    Json::Value area;
    JsoncppParseRead::ReadStringToJson(cmd_data, area);
    if (area.isMember("forbid_areas") && area["forbid_areas"].type() == Json::objectValue) {
        // evb.SendEvent(EV_APP_SET_FORBID_AREA);
    }

    if (FileUtils::WriteBinaryFile(AREA_SETTING, cmd_data, cmd_len) == cmd_len) {
        LOGI("save area success");
        area_flag = true;
    }
    return 1;
}

int32_t FindDeviceAndReport(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    // 发送重定位事件 + 等待返回结果，上报两个坐标 本地地图 + 世界地图
    robot_pose_flag = true;
    return 1;
}

#define ACT_FUNC [](ControlAction * action, const char *cmd_data, int32_t cmd_len) -> int32_t
static ControlAction ControlActionLut[] = {
    {"mow_regular", EV_SET_TIMETACTICS, SendEventAndRData},
    {"ctl_remote", -1, ControlChassis},
    {"mow_point", EV_START_GO_TARGET_POINT_CMD, MowPointCtl}, // 定点到达
    {"local_time", EV_APP_SET_SYSTEM_TIME,SendEventAndRData}, // app对时，时区+年月日时分秒
    {"req_all_path", -1, ACT_FUNC {
        uint64_t now = GetSystemTick();
        struct tm *t = GetSystemLocalTime(now);
        snprintf(path_file_name, sizeof(path_file_name), "%02d%02d%02d_%02d%02d%02d_path.txt", t->tm_year + 1900, t->tm_mon + 1,
                t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
        st_state.need_send_his_path = true;
        LOGD("need_send_his_path:%d, %s", st_state.need_send_his_path, path_file_name);
        return 1;
    }},
    {"req_dev_online", -1, ACT_FUNC{return 1;}},
    {"app_state", -1, ACT_FUNC{return 1;}},
    {"mow_start", EV_START_MOW_CMD, SendEventOnly},
    {"mow_pause", EV_PAUSE_MOW_CMD, SendEventOnly},
    {"mow_continue", EV_START_MOW_CMD, SendEventOnly},
    {"charge_start", EV_START_FIND_CHARGE_CMD, SendEventOnly},
    {"charge_pause", EV_STOP_FIND_CHARGE_CMD, SendEventOnly},
    {"factory_resume", EV_FACTORY_RESET_CMD, SendEventOnly},
    {"ota_start", EV_FIRMWARE_UPGRADE_START, OTAProgress},
    {"distribution_net", EV_BT_DISTRIBUTION_NETWORK, Distribution_Network},
    {"ctl_mapping", -1, ApControlMapping},
    {"pin_input", -1, CheckPinAndSend},
    {"ctl_cutter",     -1,                        ACT_FUNC{
        if(cmd_len > 0){
            ModCutterLiftCtl cutter_lift;
            cutter_lift.pwm    = 0;
            cutter_lift.height = *((int32_t *)cmd_data);
            shm_mod.SetModByID(MOD_ID_CUTTER_LIFT_CTL, &cutter_lift);
            return 1;
        }
        return 0;
    }},    
    {"ctl_rainer",     -1,                        ACT_FUNC{
        if(cmd_len > 0) {
            Json::Value data;
            JsoncppParseRead::ReadStringToJson(cmd_data, data);
            if (data.isMember("switch") && data["switch"].isInt()) {
                rain_switch = data["switch"].asInt();
            }
            mp_cfg.SetInt("rain_switch", rain_switch);
            if (data.isMember("continue_time") && data["continue_time"].isInt()) {
                rain_continue_time = data["continue_time"].asInt();
            }
            LOGI("rain_switch:%d, rain_continue_time:%d", rain_switch, rain_continue_time);
            mp_cfg.SetInt("rain_end_continue_mow_time", rain_continue_time);
            return 1;
        }
        return 0;
    }},
    {"pincode_reset", -1,                         ACT_FUNC{
        if(cmd_len > 0){
            pin_code = atoi(cmd_data);
            LOGD("pincode reset to : %d\n", pin_code);
            mp_cfg.SetInt("pin_code", pin_code);
            BASECOMPONENT->Set("/state/reported/pin_code/", cmd_data);
            return 1;
        }
        return 1;
    }},
    {"voice_set", -1, SetVoice},
    {"area_set", -1, AreaSet},
    {"custom_area_mow_start", EV_START_CUSTOM_AREA_MOW_CMD, SendEventOnly},
    {"param_set", -1,                               ACT_FUNC{
        if (cmd_len > 0) {
            Json::Value data;
            JsoncppParseRead::ReadStringToJson(cmd_data, data);
            int count = 0, mode = 0, height = 0;
            if (data.isMember("mow_count") && data["mow_count"].isInt()) {
                count = data["mow_count"].asInt();
                mp_cfg.SetInt("mow_count", count);
            }
            if (data.isMember("mow_mode") && data["mow_mode"].isInt()) {
                mode = data["mow_mode"].asInt();
                mp_cfg.SetInt("mow_mode", mode);
            }
            if (data.isMember("cutter_height") && data["cutter_height"].isInt()) {
                height = data["cutter_height"].asInt();
                mp_cfg.SetInt("cutter_height", height);
            }
            if (count != 0 || mode != 0 || height != 0) param_set_flag = true;
            LOGI("recv param_set, mow_count:%d, mow_mode:%d, cutter_height:%d", count, mode, height);
            return 1;
        }
        return 0;
    }},
    {"find_robot", -1, FindDeviceAndReport},
    {"get_all_props", -1,                           ACT_FUNC{
        send_all_props_flag = true;
        return 1;
    }},
    {"anti_loss_switch", -1,                        ACT_FUNC{
        anti_loss_switch = *((int32_t *)cmd_data);
        return 1;
    }},
    {"log_switch", -1,                              ACT_FUNC{
        log_switch = *((int32_t *)cmd_data);
        return 1;
    }},
    {"indoor_switch", -1,                           ACT_FUNC{
        indoor_switch = *((int32_t *)cmd_data);
        if (indoor_switch == 1) {
            LOGD("recv app enter indoor_switch");
            evb.SendEvent(EV_INDOOR_MODE_ENTER);
        } else {
            LOGD("recv app exit indoor_switch");
            evb.SendEvent(EV_INDOOR_MODE_EXIT);
        }
        return 1;
    }},
    {"delete_map", EV_CLEAN_NAVIMAP, SendEventOnly},
    {"remote_ctl", -1,                              ACT_FUNC{
        // 电机控制时间单次上限为2s
        Json::Value data;
        JsoncppParseRead::ReadStringToJson(cmd_data, data);
        int set_speed_v_ = 0, set_speed_w_ = 0;
        if (data.isMember("speed_v") && data["speed_v"].isInt()) {
            set_speed_v_ = data["speed_v"].asInt();
        }
        if (data.isMember("speed_w") && data["speed_w"].isInt()) {
            set_speed_w_ = data["speed_w"].asInt();
        }
        CarrierIo::SetSpeed(set_speed_v_, set_speed_w_);
        LOGD("app remote ctl set_speed_v_:%d, set_speed_w_:%d", set_speed_v_, set_speed_w_);
        return 1;
    }}
};

int32_t IotControlCallBack(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len) {
    LOGI("iot_control_cmd:%s\n%s\n", ctrl_cmd, cmd_data);
    if (ctrl_cmd == NULL)
        return -1;
    for (uint32_t i = 0; i < sizeof(ControlActionLut) / sizeof(ControlAction); i++) {
        if (strcmp(ctrl_cmd, ControlActionLut[i].cmd) == 0) {
            if (ControlActionLut[i].action == NULL) return 0;
            return ControlActionLut[i].action(ControlActionLut + i, cmd_data, cmd_len);
        }
    }
    return 0;
}
void UpdateIotData(BaseIot *iot) {
    static int32_t last_battery_level = 0;
    static uint8_t connect_flag = 0;
    static int32_t last_send_path_time = NowMs();
    if (!iot->IsConnected() && !BLE_CLIENT->IsConnected()) {
        connect_flag = 0;
        return;
    }

    if (!connect_flag) {
        connect_flag = 1;
        iot->PostJson();
        LOGI("publish global property ok!!!\n");
        LOGI("this is %d connect_net\n", st_state.connect_count);
        st_state.connect_count++;
    }

    if (remote_build_map_status.HasChanged()) {
        LOGD("build_map_change");
        BASECOMPONENT->Set("/state/reported/ctl_mapping/state/", buildmap_srings[remote_build_map_status]);
        iot->PostJson("/state/reported/ctl_mapping");
        LOGD("ctl_mapping_state:%ld,%s", remote_build_map_status.GetValue(), buildmap_srings[remote_build_map_status]);
        remote_build_map_status.Reset();
    }
    if (ble_connected_flag.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/bt_state/", (int32_t)ble_connected_flag.GetValue());
        iot->PostJson("/state/reported/bt_state");
        LOGI("iot_ble_connected:%ld\n", ble_connected_flag.GetValue());
        ble_connected_flag.Reset();
    }
    if (wifi_connected_flag.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/wifi_state/", (int32_t)wifi_connected_flag.GetValue());
        iot->PostJson("/state/reported/wifi_state");
        LOGI("iot_wifi_connected:%d", wifi_connected_flag.GetValue());
        wifi_connected_flag.Reset();
    }
    if (connected_4G_flag.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/4g_state/", (int32_t)connected_4G_flag.GetValue());
        iot->PostJson("/state/reported/4g_state");
        LOGI("iot_4G_connected:%ld\n", connected_4G_flag.GetValue());
        connected_4G_flag.Reset();
    }
    if (connected_rTK_flag.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/rtk_state/", (int32_t)connected_rTK_flag.GetValue());
        iot->PostJson("/state/reported/rtk_state");
        LOGI("iot_RTK_connected:%ld\n", connected_rTK_flag.GetValue());
        connected_rTK_flag.Reset();
    }
    
    if (current_mow_status.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/mode/", ModeStrings[current_mow_status]);
        iot->PostJson("/state/reported/mode");
        LOGI("current_mow_status:%ld, %s\n", current_mow_status, ModeStrings[current_mow_status]);
        current_mow_status.Reset();
    }

    if (err_code.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/err_code/", err_code);
        iot->PostJson("/state/reported/err_code");
        LOGI("current_err_code:%ld\n", err_code);
        err_code.Reset();
    }

    if (event_code.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/event_code/", event_code);
        iot->PostJson("/state/reported/event_code");
        LOGI("current_event_code:%ld\n", event_code);
        event_code.Reset();
    }

    ModBatteryFb bat;
    shm_mod.GetModByID(MOD_ID_BATTERY_FB, &bat);
    if (last_battery_level != bat.real_battery_level) {
        LOGD("last_battery_level:%d, current_battery_level:%d", last_battery_level, bat.real_battery_level);
        BASECOMPONENT->Set("/state/reported/elec/", bat.real_battery_level);
        iot->PostJson("/state/reported/elec");
        last_battery_level = bat.real_battery_level;
    }

    if (pin_code.HasChanged()) {
        
        iot->PostJson("/state/reported/pin_code");
        LOGI("current_pin_code:%ld\n", pin_code.GetValue());
        pin_code.Reset();
    }

    if (rain_switch.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/rain_switch/", rain_switch);
        iot->PostJson("/state/reported/rain_switch");
        LOGI("current_rain_swith:%d\n", rain_switch);
        rain_switch.Reset();
    }

    if (rain_continue_time.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/rain_continue_time/", rain_continue_time);
        iot->PostJson("/state/reported/rain_continue_time");
        LOGI("current_rain_continue_time:%d\n", rain_continue_time);
        rain_continue_time.Reset();
    }

    if (mow_regular_flag.HasChanged()) {
        int len = FileUtils::GetFileSize(TIMING_CONFIG);
        char *set_time = new char[len];
        FileUtils::ReadBinaryFile(TIMING_CONFIG, set_time, len);
        cJSON *root = cJSON_Parse(set_time);
        if (root == nullptr) {
            LOGE("root is null");
        }
        if (cJSON_IsObject(root) == false) {
            LOGD("root is not cjson");
        }
        BASECOMPONENT->Set("/state/reported/", "appointment", root);
        iot->PostJson("/state/reported/appointment");
        LOGI("current_appointment:\n%s\n", set_time);
        mow_regular_flag.Reset();
        delete[] set_time;
        set_time = nullptr;
    }

    if (param_set_flag.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/param_set/cutter_height/", mp_cfg.GetInt("cutter_height", 50));
        BASECOMPONENT->Set("/state/reported/param_set/mow_count/", mp_cfg.GetInt("mow_count", 1));
        BASECOMPONENT->Set("/state/reported/param_set/mow_mode/", mp_cfg.GetInt("mow_mode", 0));
        iot->PostJson("/state/reported/param_set");
        param_set_flag.Reset();
    }

    if (area_flag.HasChanged()) {
        if (FileUtils::FileExist(AREA_SETTING) == false) {
            LOGE("%s not exist", AREA_SETTING);
            return;
        }
        int len = FileUtils::GetFileSize(AREA_SETTING);
        if (len > 0) {
            char *area = new char[len];
            if (FileUtils::ReadBinaryFile(AREA_SETTING, area, len) <= 0) {
                LOGE("read %s fail", AREA_SETTING);
                return;
            }
            cJSON *root = cJSON_Parse(area);
            BASECOMPONENT->Set("/state/reported/", "area", root);
            iot->PostJson("/state/reported/area");
            area_flag.Reset();
            delete[] area;
            area = nullptr;
        }
    }

    if (robot_pose_flag.HasChanged()) {
        ModFusionPoseFb fusion_pose_fb;
        shm_mod.GetModByID(MOD_ID_FUSION_POSE_FB, &fusion_pose_fb);
        Pose2D pos = Pose2D(fusion_pose_fb.trans_x / 1000.0f, fusion_pose_fb.trans_y / 1000.0f, fusion_pose_fb.yaw / 1000.0f);
        BASECOMPONENT->Set("/state/reported/robot_pose/Pose2D/x/", pos.x);
        BASECOMPONENT->Set("/state/reported/robot_pose/Pose2D/y/", pos.y);
        BASECOMPONENT->Set("/state/reported/robot_pose/Pose2D/angle/", pos.Phi());
        ModRTKFB rtk_fb;
        shm_mod.GetModByID(MOD_ID_RTK_XYZ_FB, &rtk_fb);
        BASECOMPONENT->Set("/state/reported/robot_pose/PoseRtk/lat/", rtk_fb.lat);
        BASECOMPONENT->Set("/state/reported/robot_pose/PoseRtk/lat_dir/", rtk_fb.lat_dir);
        BASECOMPONENT->Set("/state/reported/robot_pose/PoseRtk/lon/", rtk_fb.lon);
        BASECOMPONENT->Set("/state/reported/robot_pose/PoseRtk/lon_dir/", rtk_fb.lon_dir);
        iot->PostJson("/state/reported/robot_pose");
        robot_pose_flag.Reset();
        LOGI("app->iot repot robot pose");
    }

    if (send_all_props_flag.HasChanged()) {
        iot->PostJson();    // 全量下发
        send_all_props_flag.Reset();
    }

    if (anti_loss_flag.HasChanged()) {
        if (iot->PostJson("/state/reported/anti_loss_pose") == 0) {
            evb.SendEvent(EV_APP_ANTI_LOSS_POSE_UPDATE);
            anti_loss_flag.Reset();
        }
    }
    if (map_name_flag.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/map_file_name/", map_file_name);
        iot->PostJson("/state/reported/map_file_name");
        mp_cfg.SetString("map_file_name", map_file_name);   // 地图名字保存到设备
        map_name_flag.Reset();
    }
    if (path_name_flag.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/path_file_name/", path_file_name);
        iot->PostJson("/state/reported/path_file_name");
        mp_cfg.SetString("path_file_name", path_file_name);
        path_name_flag.Reset();
    }
    if (record_name_flag.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/record_file_name/", record_file_name);
        iot->PostJson("/state/reported/record_file_name");
        record_name_flag.Reset();
    }
    if (delete_map_flag.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/delete_map/", delete_map_flag);
        iot->PostJson("/state/reported/delete_map");
        delete_map_flag.Reset();
        // 删除地图成功，需要同时修改地图和路径文件名字属性
        memset(map_file_name, 0, sizeof(map_file_name));
        memset(path_file_name, 0, sizeof(path_file_name));
        map_name_flag = true;
        path_name_flag = true;
    }
    if (anti_loss_switch.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/anti_loss_switch/", anti_loss_switch);
        iot->PostJson("/state/reported/anti_loss_switch");
        LOGI("current anti_loss_switch:%d", anti_loss_switch);
        anti_loss_switch.Reset();
    }
    if (log_switch.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/log_switch/", log_switch);
        iot->PostJson("/state/reported/log_switch");
        LOGI("current log_switch:%d", log_switch);
        log_switch.Reset();
    }
    if (indoor_switch.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/indoor_switch/", indoor_switch);
        iot->PostJson("/state/reported/indoor_switch");
        LOGI("current indoor_switch:%d", indoor_switch);
        indoor_switch.Reset();
    }

    if (AppointmentChangeFlag) {
        AppointmentChangeFlag = false;
        iot->PostJson("/state/reported/appointment");
    }

    if (CleanMapPathFlag || (NowMs() - last_send_path_time > 2000)) {
        // LOGD("CleanMapPathFlag:%d, NowMs():%u, last_send_path_time:%u", CleanMapPathFlag, NowMs(), last_send_path_time);
        int32_t data_len = 0;
        char *curpath = BASECOMPONENT->GetPathData(32, &data_len);
        if (curpath != NULL && data_len > 0) {
            LOGI("cur_path:%s, \ndata_len:%d", curpath, data_len);
            BASECOMPONENT->Set("/state/reported/curpath/", curpath);
            iot->PostJson("/state/reported/curpath");
            last_send_path_time = NowMs();
        }
    }

    if (iot->IsConnected()) {
        static uint8_t send_fail_flag = 0;
        static uint64_t send_fail_time = 0;
        if (send_fail_flag == 1) {
            if (NowMs() - send_fail_time > 8000) { // 距离上次发送失败大于8s后才发
                send_fail_time = NowMs();
                st_state.need_send_his_path = true;
                LOGD("NowMs():%u,send_fail_time:%u, need_send_his_path:%d",NowMs(),send_fail_time, st_state.need_send_his_path);
            }
        }
        if (st_state.need_send_his_path) {
            send_fail_flag = 0;
            int32_t data_len = 0;
            char *send_str = BASECOMPONENT->GetHistoryPathData(&data_len);
            if (send_str != NULL && data_len > 0) {
                LOGD("his_path_data:%p,data:%d", send_str, data_len);
                int32_t ret = iot->HandleFile(path_file_name, "path", METHOD_POST, (const uint8_t *)send_str, data_len);
                if (ret == POST_SUCCESS) {
                    st_property.update_his_path = NowMs();
                    st_state.need_send_his_path = false;
                    path_name_flag = true;
                } else {
                    send_fail_time = NowMs();
                    send_fail_flag = 1;
                    LOGI("path_s3_fail\n");
                }
            } else {
                LOGE("get path data error, %s", path_file_name);
                send_fail_flag = 1;
                st_state.need_send_his_path = false;
            }
        }
        if (st_state.need_send_map) {
            MapUpdateFlag = false;
            int32_t data_len = 0;
            static uint8_t data_times = 0;
            char *send_str = BASECOMPONENT->GetRemoteMapData(&data_len);
            LOGD("map_data:%p,data_len:%d", send_str, data_len);
            if (send_str != NULL && data_len > 0) {                
                // snprintf(map_file_name, sizeof(map_file_name), "remote_map.txt");
                int32_t ret = iot->HandleFile(map_file_name, "map", METHOD_POST, (const uint8_t *)send_str, data_len);   //发到s3服务器
                if (ret == POST_SUCCESS) {
                    SHM_PATH->GetMowArea(st_property.mowing_area);
                    LOGI("map send success,mowing_area:%d", st_property.mowing_area);               // 地图面积
                    BASECOMPONENT->Set("/state/reported/mowing_area/", st_property.mowing_area);    // 打包
                    iot->PostJson("/state/reported/mowing_area");                                   // 发送端口
                    st_state.need_send_map = false;
                    map_name_flag = true;   // 文件上传成功再更新影子属性
                } else {
                    LOGE("map_send_fail\n");
                }
            } else {
                if (++data_times > 4) {
                    data_times = 0;
                    st_state.need_send_map = false;
                }
            }
        }

        if (need_send_log.HasChanged()) {
            log_mutex.lock();
            std::vector<std::string> file;
            FileUtils::GetRegFileListWaitoutDots(DEVICE_TEXT_LOG_FILE_PATH, file);
            if (file.size() >= 2) {
                int32_t data_len = 0;
                char cur_send_file_name[128] = {0};
                char last_log_file_path[256] = {0};
                if (strcmp(file[0].c_str(), log_file_name) == 0) {
                    snprintf(cur_send_file_name, sizeof(cur_send_file_name), file[1].c_str());
                } else {
                    snprintf(cur_send_file_name, sizeof(cur_send_file_name), file[0].c_str());
                }
                snprintf(last_log_file_path, sizeof(last_log_file_path), "%s/%s", DEVICE_TEXT_LOG_FILE_PATH, cur_send_file_name);
                const char *send_str = BASECOMPONENT->GetTextLogData(last_log_file_path, &data_len);
                if (send_str != NULL && data_len > 0) {
                    int32_t ret = iot->HandleFile(cur_send_file_name, "device", METHOD_POST, (const uint8_t *)send_str, data_len);
                    LOGD("send log file %s, data_len:%d",last_log_file_path, data_len);
                    if (ret == POST_SUCCESS) {
                        if (FileUtils::RemoveFile(last_log_file_path) == true) {
                            LOGI("%s send ok remove ok", last_log_file_path);
                        } else {
                            LOGW("%s send ok remove fail", last_log_file_path);
                        }
                        txt_log_nums -= 1;
                        need_send_log.Reset();
                    } else {
                        LOGW("%s send fail", last_log_file_path);
                    }
                    //     char send_path[256] = {0};
                    //     snprintf(send_path, sizeof(send_path), "device_log/%s", cur_send_file_name);
                    //     if (iot->PutFile(send_path, (uint8_t *)send_str, data_len, NULL) != 0) {
                    //         LOGE("%s, log send fail, data_len:%d", last_log_file_path, data_len);
                    //     } else {
                    //         FileUtils::RemoveFile(last_log_file_path);
                    //         need_send_log.Reset();
                    //     }
                }
            }
            log_mutex.unlock();
        }

        if (need_send_image.HasChanged()) {
            log_mutex.lock();
            std::vector<std::string> cl_file;
            FileUtils::GetRegFileListWaitoutDots(CLOSED_LOOP_FILE_DIR, cl_file);
            if (cl_file.size() >= 2) {
                char cur_send_drc_name[128] = {0};
                char cur_send_drc_path[256] = {0};
                if (strcmp(cl_file[0].c_str(), cl_drc_name) == 0) {
                    snprintf(cur_send_drc_name, sizeof(cur_send_drc_name), cl_file[1].c_str());
                } else {
                    snprintf(cur_send_drc_name, sizeof(cur_send_drc_name), cl_file[0].c_str());
                }
                snprintf(cur_send_drc_path, sizeof(cur_send_drc_path), "%s/%s", CLOSED_LOOP_FILE_DIR, cur_send_drc_name);
                if (FileUtils::FileExist(cur_send_drc_path) == true) {
                    int data_len = FileUtils::GetFileSize(cur_send_drc_path);
                    if (data_len > 0) {
                        char *send_str = new char[data_len];
                        FileUtils::ReadBinaryFile(cur_send_drc_path, send_str, data_len);
                        int32_t ret = iot->HandleFile(cur_send_drc_name, "picture", METHOD_POST, (const uint8_t *)send_str, data_len);
                        if (ret == POST_SUCCESS) {
                            LOGI("%s image file send ok", cur_send_drc_path);
                            FileUtils::RemoveFile(cur_send_drc_path);
                            cl_drc_nums -= 1;
                            need_send_image.Reset();
                        } else {
                            LOGE("%s send fail, data_len:%d", cur_send_drc_path, data_len);
                        }
                        // char send_path[256] = {0};
                        // snprintf(send_path, sizeof(send_path), "image/%s", send_name);
                        // if (iot->PutFile(send_path, (uint8_t *)send_str, data_len, nullptr) != 0) {
                        //     LOGE("%s send fail, data_len:%d", send_path, data_len);
                        // } else {
                        //     need_send_image.Reset();
                        // }
                    }
                }
            }
            log_mutex.unlock();
        }
    }
    if (ota_running) {
        static int last_progress = 0;
        int progress = 0;
        BASECOMPONENT->Get("/state/reported/ota_status/ota_progress/", &progress);
        if (progress != last_progress) {
            last_progress = progress;
            iot->PostJson("/state/reported/ota_status");
        }
        char *ota_state = nullptr;
        BASECOMPONENT->Get("/state/reported/ota_status/ota_state/", ota_state, sizeof("ota_state"));
        if (ota_state != nullptr && (strcmp((const char *)ota_state, "success") == 0 || strcmp((const char *)ota_state, "failed") == 0)) {
            ota_running = false;
        }
    }

    if (st_state.need_send_mowrec) {
        LOGD("put mowrec ret = %d\n", st_state.need_send_mowrec);
        BASECOMPONENT->is_need_update_record_ = true;
        int32_t data_len = 0;
        char *send_str = BASECOMPONENT->GetRecordData(&data_len);
        LOGI("send_mowrec:len:%d, \n%s\n", data_len, send_str);
        int32_t ret = iot->HandleFile(record_file_name, "record", METHOD_POST, (const uint8_t *)send_str, data_len);
        if (ret == POST_SUCCESS) {
            st_state.need_send_mowrec = 0;
            BASECOMPONENT->is_need_update_record_ = false;
            evb.SendEvent(EV_SAVE_CLEAN_RECORD_DONE);
            record_name_flag = true;    // 文件上传成功再更新影子属性
            LOGI("mower record send success");
        } else {
            LOGE("mower record send fail");
        }

        // // sts发送
        // char send_path[256] = {0};
        // snprintf(send_path, sizeof(send_path), "record/%s", record_file_name);
        // HttpResponse response;
        // if (iot->PutFile(send_path, (uint8_t *)send_str, strlen(send_str), &response) != 0) {
        //     LOGE("%s send fail", send_path);
        // } else {
        //     st_state.need_send_mowrec = 0;
        // }
    }

    // 割草时间、割草面积
    uint32_t cur_mowing_time = 0;
    SHM_PATH->GetMowTime(cur_mowing_time);
    if (cur_mowing_time - mowing_time > 60) {
        LOGD("mow_time change: last_time:%d, cur_time:%d", mowing_time, cur_mowing_time);
        mowing_time = cur_mowing_time;
    }
    if (mowing_time.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/mowing_time/", mowing_time);
        iot->PostJson("/state/reported/mowing_time");
        mowing_time.Reset();
    }
    ModMowRecordFb mow_record_fb;
    shm_mod.GetModByID(MOD_ID_MOW_RECORD, &mow_record_fb);
    int32_t cur_mow_area = static_cast<int>(mow_record_fb.mow_area);
    if (cur_mow_area - mowing_area >= 1) {
        LOGD("mow_area change: last_area:%d, cur_area:%d, map_area:%d", mowing_area, cur_mow_area, static_cast<int>(mow_record_fb.map_area));
        mowing_area = cur_mow_area;
    }
    if (mowing_area.HasChanged()) {
        BASECOMPONENT->Set("/state/reported/mowing_area/", mowing_area);
        iot->PostJson("/state/reported/mowing_area");
        mowing_area.Reset();
    }

    CleanMapPathFlag = false;
}

void LogInit() {
    if (FileUtils::FileDirExists(DEVICE_TEXT_LOG_FILE_PATH) == false) {
        if (FileUtils::CreateDir(DEVICE_TEXT_LOG_FILE_PATH) == false) {
            LOGE("%s mkdir fail, don`t allow write log");
            return;
        }
    }
    std::vector<std::string> file;
    FileUtils::GetRegFileListWaitoutDots(DEVICE_TEXT_LOG_FILE_PATH, file);
    if (file.empty() == true) {
        uint64_t now = GetSystemTick();
        struct tm *t = GetSystemLocalTime(now);
        snprintf(log_file_name, sizeof(log_file_name), "%02d%02d%02d_%02d%02d%02d_log.txt", t->tm_year + 1900, t->tm_mon + 1,
                t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
        snprintf(log_file_path, sizeof(log_file_path), "%s/%s", DEVICE_TEXT_LOG_FILE_PATH, log_file_name);
        txt_cur_size_ = MAX_TXT_LOG_SIZE;
        txt_log_nums = 1;
    } else {
        txt_log_nums = file.size();
        int index = 0;
        while (index < txt_log_nums) {
            snprintf(log_file_name, sizeof(log_file_name), file[index].c_str());
            snprintf(log_file_path, sizeof(log_file_path), "%s/%s", DEVICE_TEXT_LOG_FILE_PATH, log_file_name);
            if (MAX_TXT_LOG_SIZE - FileUtils::GetFileSize(log_file_path) > 1024) {
                break;
            }
            index++;
        }
        txt_cur_size_ = MAX_TXT_LOG_SIZE - FileUtils::GetFileSize(log_file_path);
    }
    LOGD("txt_log_nums:%d, log_file_path:%s, log_file_name:%s, txt_cur_size_:%d", txt_log_nums, log_file_path, log_file_name, txt_cur_size_);
    frame_buffer_ = new uint8_t[10240];
    log_frame_.buffer = frame_buffer_;
    log_frame_.buffer_len = 10240;

    // init closed lopp data
    if (FileUtils::FileDirExists(CLOSED_LOOP_FILE_DIR) == false) {
        if (FileUtils::CreateDir(CLOSED_LOOP_FILE_DIR) == false) {
            LOGE("%s mkdir fail\n", CLOSED_LOOP_FILE_DIR);
            return;
        }
    }
    shm_closed_loop_ptr_ = new SharedMemory(SHM_PERCEPTION_CLOSE_LOOP_FILE, MAX_PERCEPTION_CLOSE_LOOP_SIZE);
    closed_loop_data_    = new uint8_t[MAX_PERCEPTION_CLOSE_LOOP_SIZE];
    std::vector<std::string> cl_file;
    FileUtils::GetRegFileListWaitoutDots(CLOSED_LOOP_FILE_DIR, cl_file);
    if (cl_file.empty() == true) {
        uint64_t now = GetSystemTick();
        struct tm *t = GetSystemLocalTime(now);
        snprintf(cl_drc_name, sizeof(cl_drc_name), "%02d%02d%02d_%02d%02d%02d_image.drc", t->tm_year + 1900, t->tm_mon + 1,
                t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
        snprintf(cl_drc_path, sizeof(cl_drc_path), "%s/%s", CLOSED_LOOP_FILE_DIR, cl_drc_name);
        cl_cur_size = MAX_TXT_LOG_SIZE;
        cl_drc_nums = 1;
    } else {
        cl_drc_nums = cl_file.size();
        int index = 0;
        while (index < cl_drc_nums) {
            snprintf(cl_drc_name, sizeof(cl_drc_name), cl_file[index].c_str());
            snprintf(cl_drc_path, sizeof(cl_drc_path), "%s/%s", CLOSED_LOOP_FILE_DIR, cl_drc_name);
            if (CLOSED_LOOP_FILE_SIZE - FileUtils::GetFileSize(cl_drc_path) > (100 * 1024)) {
                break;
            }
            index++;
        }
        cl_cur_size = CLOSED_LOOP_FILE_SIZE - FileUtils::GetFileSize(cl_drc_path);
    }
    LOGD("cl_drc_nums:%d, cl_drc_path:%s, cl_drc_name:%s, cl_cur_size:%d", cl_drc_nums, cl_drc_path, cl_drc_name, cl_cur_size);
}

void WriteTextLog() {
    int32_t pop_len = 0;
    log_mutex.lock();
    do {
        memset(log_frame_.buffer, 0, log_frame_.buffer_len);
        log_frame_.head.frame_type = (int8_t)LogType::STRING_LOG;
        pop_len = log_consumer_.PopTypeFrame(log_frame_, 5);
        if (pop_len <= 0) {
            break;
        }
        if (pop_len > 0 && pop_len != static_cast<int>(((LogHead *)(frame_buffer_))->real_len + sizeof(LogHead))) {
            LogType pop_frame_type = ((LogHead *)frame_buffer_)->data_type;
            uint8_t *log_data = frame_buffer_ + sizeof(LogHead);
            log_data[pop_len] = '\0';
            LOGD("WriteTextLog pop_len:%d, real_data_len:%d, pop_frame_type:%d frame_buffer_:%s\n", pop_len,
                   ((LogHead *)(frame_buffer_))->real_len + sizeof(LogHead), (int8_t)pop_frame_type, log_data);
            break;
        }

        // 判断当前文件可用空间
        int32_t write_len = ((LogHead *)(frame_buffer_))->real_len;
        if (txt_cur_size_ < write_len) {
            txt_log_nums += 1;
            while (txt_log_nums > MAX_TXT_LOG_NUM) {
                char oldest_file_name[128] = {0};
                FileUtils::GetOldestFile(DEVICE_TEXT_LOG_FILE_PATH, oldest_file_name, sizeof(oldest_file_name));
                FileUtils::RemoveFile(oldest_file_name);
                txt_log_nums -= 1;
                LOGD("remove oldest log file %s", oldest_file_name);
            }
            txt_cur_size_ = MAX_TXT_LOG_SIZE;
            uint64_t now = GetSystemTick();
            struct tm *t = GetSystemLocalTime(now);
            snprintf(log_file_name, sizeof(log_file_name), "%02d%02d%02d_%02d%02d%02d_log.txt", t->tm_year + 1900, t->tm_mon + 1, 
                    t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
            snprintf(log_file_path, sizeof(log_file_path), "%s/%s", DEVICE_TEXT_LOG_FILE_PATH, log_file_name);
            LOGD("new txt log file:%s, txt_log_nums:%d", log_file_path, txt_log_nums);
        }

        int32_t ret = FileUtils::AppendTextToFile(log_file_path, (char *)(frame_buffer_ + sizeof(LogHead)), write_len);
        if (ret != write_len) {
            LOGE("Error writting to file\n");
        }
        txt_cur_size_ -= ret;
    } while (pop_len > 0);

    if (log_switch == 1 && current_mow_status == MowStatus::MS_CHARGING && st_state.is_wifi_sta_success == 1 && txt_log_nums > 1) {
        LOGD("need_send_log");
        need_send_log = true;
    }

    log_mutex.unlock();
}

void WriteClosedLoopData() {
    if (FileUtils::FileDirExists(CLOSED_LOOP_FILE_DIR) == false) {
        return;
    }
    static uint64_t last_time = 0;
    if (log_switch == 1 && current_mow_status == MowStatus::MS_CHARGING && st_state.is_wifi_sta_success == 1 && cl_drc_nums > 1) {
        LOGD("need_send_image");
        need_send_image = true;
    }

    if (shm_closed_loop_ptr_->GetDataWriteTime() == last_time || shm_closed_loop_ptr_->GetDataUseLen() == 0) {
        // LOGD("last_time:%llu, time:%llu, len:%d",last_time, shm_closed_loop_ptr_->GetDataWriteTime(), shm_closed_loop_ptr_->GetDataUseLen());
        return;
    }
    int32_t closed_loop_data_len = shm_closed_loop_ptr_->GetDataUseLen();
    if (shm_closed_loop_ptr_->MemGet(closed_loop_data_, closed_loop_data_len) != closed_loop_data_len) {
        LOGE("get closed_loop data fail");
        return;
    }

    log_mutex.lock();
    last_time = shm_closed_loop_ptr_->GetDataWriteTime();

    if (cl_cur_size < closed_loop_data_len) {
        cl_drc_nums += 1;
        while (cl_drc_nums > CLOSED_LOOP_FILE_NUM) {
            char oldest_file_name[128] = {0};
            FileUtils::GetOldestFile(CLOSED_LOOP_FILE_DIR, oldest_file_name, sizeof(oldest_file_name));
            FileUtils::RemoveFile(oldest_file_name);
            cl_drc_nums -= 1;
            LOGD("remove oldest log file %s", oldest_file_name);
        }
        cl_cur_size = CLOSED_LOOP_FILE_SIZE;
        uint64_t now = GetSystemTick();
        struct tm *t = GetSystemLocalTime(now);
        snprintf(cl_drc_name, sizeof(cl_drc_name), "%02d%02d%02d_%02d%02d%02d_image.drc", t->tm_year + 1900, t->tm_mon + 1,
                 t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
        snprintf(cl_drc_path, sizeof(cl_drc_path), "%s/%s", CLOSED_LOOP_FILE_DIR, cl_drc_name);
        LOGD("new closed loop file:%s, cl_drc_nums:%d", cl_drc_path, cl_drc_nums);
    }

    int32_t ret = FileUtils::AppendBinaryToFile(cl_drc_path, (const char *)closed_loop_data_, closed_loop_data_len);
    if (ret != closed_loop_data_len) {
        LOGE("Error writting to %s file %d\n", cl_drc_path, closed_loop_data_len);
    }
    cl_cur_size -= ret;
    LOGD("time:%llu, len:%d, cl_cur_size:%d", last_time, ret, cl_cur_size);

    log_mutex.unlock();
}

bool check_hciconfig_output_for_error() {
    FILE* pipe = popen("hciconfig -a", "r");
    if (!pipe) {
        LOGE("popen error");
        return false;
    }
    SleepMs(2000);

    const int BUFFER_SIZE = 1024;
    char buffer[BUFFER_SIZE];

    char* found;
    while (fgets(buffer, BUFFER_SIZE, pipe) != NULL) {
        // LOGW("%s", buffer);
        found = strstr(buffer, "HCI Version");
        if (found) {
            pclose(pipe);
            return false;
        }
    }

    pclose(pipe);
    LOGW("ble restart");
    return true;
}

int main(int argc, char *argv[]) {
    
    const static iot_FSMTable fsm_table = {.nextState = {STATE_IOT_BIND, STATE_IOT_CONNECT_MQTT, STATE_IOT_RUN, STATE_IOT_ERROR},
                              .action = {iot_bind, iot_mqtt_connect, iot_run, iot_error}};
    LOGD("ble_service start...");
    iot = new IOT_TYPE();
    iot->Init();
    BLE_CLIENT->Open();
    BASECOMPONENT->SetNewCtrlMsgCallback(IotControlCallBack, BASECOMPONENT);
    wifi_client = new WifiClient();
    wifi_client->Init();
    IotJsonInit();
    EventBus evb(iot_events_list, sizeof(iot_events_list) / sizeof(EV_ID)); // 监听指定事件
    uint8_t event_buffer[1024];
    st_state.iot_state = STATE_IOT_BIND;
    WIFICONFIG->CheckNetState();
    int32_t last_write_log_file_time = NowMs();
    int32_t last_write_closed_loop_data_time = NowMs();
    int32_t last_ble_check_time = NowMs();
    LogInit();
    while (g_runing) {
        int32_t recv_len = evb.WaitEvent(event_buffer, sizeof(event_buffer), 100);
        if (recv_len > 0) {
            EvMsg msg(event_buffer, recv_len);
            if (msg.valid) {
                // 判断是否为app关注的事件
                for (uint32_t i = 0; i < sizeof(EventCodeList) / sizeof(EV_ID); i++) {
                    if (msg.id == EventCodeList[i]) {
                        event_code = msg.id;
                        break;
                    }
                }
                LOGD("msg.id:%d(%s),msg.from:%s,msg.data_len:%d", msg.id, GetEventStr(msg.id), msg.from, msg.data_len);
                switch (msg.id) {
                case EV_WIFI_STA_CONNECTED_SUCCESS:
                    st_state.is_wifi_sta_success = true;
                    st_state.is_wifi_ap_success = false;
                    st_state.is_mqtt_init = false; // 清除该标志位，避免进不了connect状态机
                    st_state.iot_state = STATE_IOT_BIND; // 如果路由器连接上，直接重新开始连接mqtt，也应该在这个时刻开始bind
                    wifi_connected_flag = true;
                    SystemUtils::GetIp(IpAddress, WIFI_NETWORK_INTERFACE, sizeof(IpAddress));
                    BASECOMPONENT->Set("/state/reported/sta_ip_addr/", IpAddress);
                    LOGI("ip:%s\nget wifi connect event\n", IpAddress);
                    break;
                case EV_WIFI_STA_CONNECTED_FAIL:
                case EV_WIFI_STA_DISCONNECTED:
                    st_state.is_wifi_sta_success = false;
                    st_state.is_wifi_ap_success = false;
                    wifi_connected_flag = false;
                    LOGI("get wifi disconnect event\n");
                    iot->SetConnected(false);
                    break;
                case EV_BT_DISTRIBUTION_NETWORK:
                    st_state.is_bt_connect = true;
                    st_state.is_wifi_sta_success = false;
                    st_state.is_wifi_ap_success = false;
                    LOGI("get blufi distribution network event\n");
                    st_state.iot_state = STATE_IOT_BIND; // 如果路由器连接上，直接重新开始连接mqtt，也应该在这个时刻开始bind
                    WIFICONFIG->Reset();
                    wifi_connected_flag = false;
                    break;
                case EV_WIFI_AP_CREATE_SUCCESS:
                    st_state.is_wifi_sta_success = false;
                    st_state.is_wifi_ap_success = true;
                    wifi_connected_flag = false;
                    LOGI("get wifi ap event\n");
                    break;
                case EV_BT_CONNECTED:
                    ble_connected_flag = true;
                    LOGI("get bt event connect\n");
                    break;
                case EV_BT_DISCONNECTED:
                    st_state.is_ble_direct_connect = 0;
                    st_state.is_bt_connect = false;
                    ble_connected_flag = false;
                    LOGI("get bt event disconnect\n");
                    break;
                case EV_4G_CONNECTED:
                    connected_4G_flag = true;
                    LOGI("get 4g event connect\n");
                    break;
                case EV_4G_DISCONNECTED:
                    connected_4G_flag = false;
                    LOGI("get 4g event disconnect\n");
                    break;
                case EV_GPS_CONNECTED:
                    connected_rTK_flag = true;
                    LOGI("get rtk event connect\n");
                    break;
                case EV_GPS_DISCONNECTED:
                    connected_rTK_flag = false;
                    LOGI("get rtk event disconnect\n");
                    break;
                case EV_BT_USER_ID:
                    st_state.is_get_user_id = true;
                    st_state.user_id = *((int32_t *)msg.data);
                    LOGI("get user id event , id = %ld\n", user_id);
                    break;
                case EV_LOCATION_PATH_UPDATA:
                    CurrentPose = *((Pose3D *)msg.data);
                    PoseUpdateFlag = true;
                    break;
                case EV_MAP_IOT_UPLOAD:
                    MapUpdateFlag = true;
                    LOGI("iot_map_update\n");
                    break;
                case EV_MS_UPDATA: {    // 割草机工作状态发生变化
                    ModUIBoardStatusFb mow_status;
                    shm_mod.GetModByID(MOD_ID_UI_BOARD_STATUS_FB, &mow_status);
                    current_mow_status = (MowStatus)mow_status.MowerStatus;
                    BASECOMPONENT->Set("/state/reported/mode/", ModeStrings[current_mow_status]);
                    if (current_mow_status == MS_SHUTDOWN && ota_running) {
                        LOGD("robot shutdown ota fail");
                        BASECOMPONENT->Set("/state/reported/ota_status/ota_state/", "failed");
                        iot->PostJson("/state/reported/ota_status");
                    }
                    LOGI("get ms_state change, cur_state = %ld\n", current_mow_status.GetValue());
                    break;
                }
                case EV_OTA_FIRMWARE_UPGRADING: {
                    *(msg.data + 4) = 0; // add string end sprintf(showstr, "C-%02d", progress);
                    OtaProgress = atoi((const char *)(msg.data + 2));
                    break;
                }
                case EV_FIRMWARE_UPGRADE_DONE: {
                    if (ota_upgrade_threadstatus == true) {
                        ota_upgrade_threadstatus = false;
                        if (ota_upgrade_thread.joinable()) {
                            ota_upgrade_thread.join();
                        }
                    }
                    LOGI("publish ota success\n");
                    BASECOMPONENT->Set("/state/reported/ota_status/ota_state/", "success");
                    iot->PostJson("/state/reported/ota_status");
                    break;
                }
                case EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL:
                case EV_FIRMWARE_UPGRADE_FAIL: {
                    LOGI("publish ota failed\n");
                    if (ota_upgrade_threadstatus == true) {
                        ota_upgrade_threadstatus = false;
                        if (ota_upgrade_thread.joinable()) {
                            ota_upgrade_thread.join();
                        }
                    }
                    BASECOMPONENT->Set("/state/reported/ota_status/ota_state/", "failed");
                    iot->PostJson("/state/reported/ota_status");
                    break;
                }
                case EV_SEND_ERRORSTR:
                    err_code = *((int32_t *)msg.data);
                    LOGI("err_code:%d", err_code.GetValue());
                    break;
                case EV_CHARGER_LOCATION:
                    LOGI("build map and get charger station\n");
                    CurrentPose = *((Pose3D *)msg.data);
                    EnableUploadPath = true;
                    CleanMapPathFlag = true;
                    LOGI("clean off and start\n");
                    break;
                case EV_ERROR_CLEARCODE:
                    BASECOMPONENT->Set("/state/reported/err_code/", 0);
                    LOGI("clear_err_code: 0\n");
                    break;
                case EV_START_RECORD_REMOTE_CONTROL_PATH:
                    LOGI("start remote control\n");
                    remote_build_map_status = REMOTE_BUILD_MAP_START;
                    break;
                case EV_RECORD_REMOTE_CONTROL_PATH_DONE: {
                    remote_build_map_status = REMOTE_BUILD_MAP_SUBGRAPH_COMPLETE;
                    uint64_t now = GetSystemTick();
                    struct tm *t = GetSystemLocalTime(now);
                    snprintf(map_file_name, sizeof(map_file_name), "%02d%02d%02d_%02d%02d%02d_map.txt", t->tm_year + 1900, t->tm_mon + 1,
                        t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
                    snprintf(path_file_name, sizeof(path_file_name), "%02d%02d%02d_%02d%02d%02d_path.txt", t->tm_year + 1900, t->tm_mon + 1,
                        t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
                    BASECOMPONENT->SetMapName(map_file_name);    // 设置割草记录地图参数 s3地图文件名字
                    BASECOMPONENT->SetPathName(path_file_name);  // 设置割草记录路径参数 s3路径文件名字
                    LOGI("sub map has done, need send map %s and path %s to s3", map_file_name, path_file_name);
                    st_state.need_send_map = true;
                    st_state.need_send_his_path = true;
                    LOGD("need_send_his_path:%d, %s", st_state.need_send_his_path, path_file_name);
                    break;
                }
                case EV_REQ_SAVE_CLEAN_RECORD: {
                    uint64_t now = GetSystemTick();
                    tm *t = GetSystemLocalTime(now);
                    snprintf(record_file_name, sizeof(record_file_name), "record_data_%02d%02d%02d_%02d%02d%02d.txt",
                        t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
                    snprintf(path_file_name, sizeof(path_file_name), "%02d%02d%02d_%02d%02d%02d_path.txt", t->tm_year + 1900, t->tm_mon + 1,
                        t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
                    BASECOMPONENT->SetPathName(path_file_name);
                    LOGI("mow has done, need send record %s and path %s to s3", record_file_name, path_file_name);
                    st_state.need_send_mowrec = 1;
                    st_state.need_send_his_path = true;
                    LOGD("need_send_his_path:%d, %s", st_state.need_send_his_path, path_file_name);
                    break;
                }
                case EV_SET_TIMETACTICS_CHANGE: {
                    mow_regular_flag = true;
                    break;
                }
                case EV_MOW_START: {
                    mowing_time = 0;
                    mowing_area = 0;
                    BASECOMPONENT->SetStartTime();  // 设置割草开始时间
                    break;
                }
                case EV_ANTI_LOSS_POSE_UPDATE: {
                    ModAntiLossPose *loss_pose = (ModAntiLossPose *)msg.data;
                    BASECOMPONENT->Set("/state/reported/anti_loss_pose/pose_type/", loss_pose->pose_type);
                    if (loss_pose->pose_type == 1) {
                        BASECOMPONENT->Set("/state/reported/anti_loss_pose/pose2d/x/", loss_pose->pose[0]);
                        BASECOMPONENT->Set("/state/reported/anti_loss_pose/pose2d/y/", loss_pose->pose[1]);
                    } else if (loss_pose->pose_type == 2) {
                        BASECOMPONENT->Set("/state/reported/anti_loss_pose/posegps/lon/", loss_pose->pose[0]);
                        BASECOMPONENT->Set("/state/reported/anti_loss_pose/posegps/lat/", loss_pose->pose[1]);
                    }
                    anti_loss_flag = true;
                    break;
                }
                case EV_FIRMWARE_UPGRADE_DOWNLOAD_SUCCESS:{
                    if (ota_upgrade_threadstatus == false) {
                        ota_upgrade_threadstatus = true;
                        ota_upgrade_thread = std::thread(OtaUpgradeThread);
                    }
                    break;
                }
                case EV_CLEAN_NAVIMAP_DONE: {
                    delete_map_flag = true;
                    LOGI("delete map success %d", delete_map_flag);
                    break;
                }
                case EV_UI_START: {
                    if (st_state.is_wifi_sta_success == true) {
                        evb.SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
                    }
                    if (ble_connected_flag == true) {
                        evb.SendEvent(EV_BT_CONNECTED);
                    }
                    break;
                }
                default:
                    break;
                }
            } else {
                LOGE("recv event msg incomplete,recv_len:%d,msg.id:%d,msg.from:%s,msg.data_len:%d", recv_len, msg.id, msg.from, msg.data_len);
            }
        }
        fsm_table.action[st_state.iot_state](iot);
        
        if (NowMs() - last_write_log_file_time > 1000) {
            WriteTextLog();
            last_write_log_file_time = NowMs();
        }

        if (NowMs() - last_write_closed_loop_data_time > 1000) {
            WriteClosedLoopData();
            last_write_closed_loop_data_time = NowMs();
        }
    
        if (NowMs() - last_ble_check_time > 5000) {
            if (check_hciconfig_output_for_error() == true) {
                // 蓝牙断连
                LOGW("ble error, try restarting Bluetooth");
                BLE_CLIENT->Close();
                BLE_CLIENT->Stop();
                system("hciconfig hci0 down");
                SleepMs(1000);
                system("hciconfig hci0 up");
                SleepMs(2000);
                BLE_CLIENT->Open();
            }
            last_ble_check_time = NowMs();
        }
    }
    if(wifi_client !=NULL)
        wifi_client->Stop();
    BLE_CLIENT->Close();
    BLE_CLIENT->Stop();
    mIotLoopThreadRunning = false;
    if (mIotLoopThread.joinable())
        mIotLoopThread.join();
    return 0;
}