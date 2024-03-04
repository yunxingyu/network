#include <stdio.h>
#include <stdlib.h>

#include "data_protocol.h"
#include "date_time.h"
#include "default_config.h"
#include "event_bus.h"
#include "event_def.h"
#include "ld_log.h"
#include "math.h"
#include "mower_def.h"
#include "shm_cfg.h"
#include "shm_mod.h"
#include "system_utils.h"
#include <thread>

#include "aws_iot.h"
#include "http_client.h"
#include "value_monitor.h"

static bool IsWifiStaConnected = false;
static bool IsWifiApConnected = false;
static bool BtConnectedFlag = false;
static bool HasBtUserId = false;
static bool OtaRunningFlag = false;
static bool MapUpdateFlag = false;
static bool PoseUpdateFlag = false;

static bool CleanMapPathFlag = 0;
static bool AppointmentChangeFlag = 0;
static bool EnableUploadPath = false;

static Pose3D CurrentPose;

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
static ValueMonitor<int32_t> UserId = 0, ErrorCode = 0, EventCode = 0, CutterHeight = 0, PinCode = 0, RainSwith = 0;
static ValueMonitor<MowStatus> CurrentMowStatus = MS_IDLE;
static ValueMonitor<bool> BleConnectedFlag = false, BreakPointUpdateFlag = false;

static int32_t OtaProgress = 0;

static ShmMod Mods;
static EventBus Evb;
static ShmCfg MpCfg;

const char *ModeStrings[] = {"idle", "pause", "charge", "sleep", "ota", "position", "globalmowing",
                             "zonemowing", "pointmowing", "mapping", "backtodock", "resume_point",
                             "shutdown", "remotectrl", "factory"};

void GetMapData(const uint8_t **map_ptr, int32_t *map_len) {
    *map_ptr = NULL;
    *map_len = 0;
}

void GetTotalPathData(const uint8_t **path_ptr, int32_t *path_len) {
    *path_ptr = NULL;
    *path_len = 0;
}

struct ControlAction {
    const char *cmd;
    int32_t event_id;
    int32_t (*action)(ControlAction *action, const char *cmd_data, int32_t cmd_len);
};
int32_t SendEventOnly(ControlAction *action, const char *cmd_data, int32_t cmd_len) {
    if (action->event_id > 0) Evb.SendEvent(action->event_id);
    return 1;
}
#define ACT_FUNC [](ControlAction * action, const char *cmd_data, int32_t cmd_len) -> int32_t
static ControlAction ControlActionLut[] = {
    {"mow_regular",    -1,                        ACT_FUNC{return 1;}},
    {"ctl_remote",     -1,                        ACT_FUNC{return 1;}},
    {"mow_point",      -1,                        ACT_FUNC{return 1;}},
    {"req_all_path",   -1,                        ACT_FUNC{return 1;}},
    {"req_dev_online", -1,                        ACT_FUNC{return 1;}},
    {"app_state",      -1,                        ACT_FUNC{return 1;}},
    {"mow_start",      EV_MOW_START,              SendEventOnly},
    {"mow_pause",      EV_STOP_KEY_PRESS,         SendEventOnly},
    {"mow_continue",   EV_MOW_RESUME,             SendEventOnly},
    {"mow_point",      EV_POINT_MOW_START,        SendEventOnly},
    {"charge_pause",   EV_STOP_KEY_PRESS,         SendEventOnly},
    {"ota_start",      EV_FIRMWARE_UPGRADE_START, SendEventOnly},
    {"charge_start",   EV_BACK_TO_CHARGER_START,  ACT_FUNC{
        if(action->event_id > 0){
            Evb.SendEvent(action->event_id);
            Evb.SendEvent(EV_HOME_ONOFF_KEY_PRESS);
        }
        return 1;
    }},   
    {"ctl_cutter",     -1,                        ACT_FUNC{
        if(cmd_len > 0){
            ModCutterLiftCtl cutter_lift;
            cutter_lift.pwm    = 0;
            cutter_lift.height = *((int32_t *)cmd_data);
            Mods.SetModByID(MOD_ID_CUTTER_LIFT_CTL, &cutter_lift);
            return 1;
        }
        return 0;
    }},    
    {"ctl_rainer",     -1,                        ACT_FUNC{
        if(cmd_len > 0){
            RainSwith = *((int32_t *)cmd_data);
            MpCfg.SetInt("rain_switch", RainSwith); 
            return 1;
        }
        return 0;        
    }},
    {"pincode_reset", -1,                         ACT_FUNC{
        if(cmd_len > 0){
            PinCode = atoi(cmd_data);
            LOGD("pincode reset to : %d\n", PinCode);
            MpCfg.SetInt("pin_code", PinCode);
            return 1;
        }
        return 1;
    }},
};

int32_t IotControlCallBack(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len) {
    LOGI("iot_control_cmd:%s\n", ctrl_cmd);
    for (uint32_t i = 0; i < sizeof(ControlActionLut) / sizeof(ControlAction); i++) {
        if (strcmp(ctrl_cmd, ControlActionLut[i].cmd) == 0) {
            if (ControlActionLut[i].action == NULL) return 0;
            return ControlActionLut[i].action(ControlActionLut + i, cmd_data, cmd_len);
        }
    }
    return 0;
}

void UpdateIotData(BaseIot *iot) {
    static int32_t last_rssi = -1, last_battery_level = 0;
    static int32_t last_send_path_time = NowMs();

    if (!iot->IsConnected()) return;

    ModBatteryFb bat;
    Mods.GetModByID(MOD_ID_BATTERY_FB, &bat);

    // check rssi
    int32_t rssi = SystemUtils::GetWifiRssi(WIFI_NETWORK_INTERFACE);
    if (rssi != last_rssi) {
        last_rssi = rssi;
        iot->Set("/property/rssi", rssi);
        iot->PostJson("/property/rssi");
        LOGI("iot_wifi_rssi:%ld\n", rssi);
    }

    if (BleConnectedFlag.HasChanged()) {
        iot->Set("/property/bt_state", BleConnectedFlag);
        iot->PostJson("/property/bt_state");
        LOGI("iot_ble_connected:%ld\n", BleConnectedFlag);
        BleConnectedFlag.Reset();
    }

    if (CurrentMowStatus.HasChanged()) {
        iot->Set("/property/mode", ModeStrings[CurrentMowStatus]);
        iot->PostJson("/property/mode");
        LOGI("current_mow_status:%ld\n", CurrentMowStatus);
        CurrentMowStatus.Reset();
    }

    if (ErrorCode.HasChanged()) {
        iot->Set("/property/err_code", ErrorCode);
        iot->PostJson("/property/err_code");
        LOGI("current_err_code:%ld\n", ErrorCode);
        ErrorCode.Reset();
    }

    if (EventCode.HasChanged()) {
        iot->Set("/property/event_code", EventCode);
        iot->PostJson("/property/event_code");
        LOGI("current_event_code:%ld\n", EventCode);
        EventCode.Reset();
    }

    if (last_battery_level != bat.real_battery_level) {
        iot->Set("/property/elec", bat.real_battery_level);
        iot->PostJson("/property/elec");
        LOGI("last_battery_level: %ld, current_battery_level:%ld\n", last_battery_level, bat.real_battery_level);
        last_battery_level = bat.real_battery_level;
    }

    if (PinCode.HasChanged()) {
        iot->Set("/property/pin_code", PinCode);
        iot->PostJson("/property/pin_code");
        LOGI("current_pin_code:%ld\n", PinCode);
        PinCode.Reset();
    }

    if (RainSwith.HasChanged()) {
        iot->Set("/property/rain_switch", RainSwith);
        iot->PostJson("/property/rain_switch");
        LOGI("current_rain_swith:%ld\n", RainSwith);
        RainSwith.Reset();
    }

    if (CutterHeight.HasChanged()) {
        iot->Set("/property/cutter_height", CutterHeight);
        iot->PostJson("/property/cutter_height");
        LOGI("current_cutter_height:%ld\n", CutterHeight);
        CutterHeight.Reset();
    }

    if (AppointmentChangeFlag) {
        AppointmentChangeFlag = false;
        iot->PostJson("/property/appointment");
    }

    if (MapUpdateFlag || CleanMapPathFlag) {
        MapUpdateFlag = false;
        // upload map
        const uint8_t *bin_data = NULL;
        int32_t bin_len = 0;
        GetMapData((const uint8_t **)&bin_data, &bin_len);
        if (bin_data != NULL && bin_len > 0) {
            iot->UploadFile(bin_data, bin_len, "map", "map");
        }
        // upload path
        GetTotalPathData(&bin_data, &bin_len);
        if (bin_data != NULL && bin_len > 0) {
            iot->UploadFile(bin_data, bin_len, "path", "path");
        }
    }

    // 每隔2s 发一次当前位置和OTA的进度
    if (CleanMapPathFlag || (NowMs() - last_send_path_time > 2000)) {
        last_send_path_time = NowMs();
        iot->PostJson("/property/CurPath");

        if (CurrentMowStatus == MS_OTA) {
            iot->PostJson("/property/ota_status");
        }
    }

    if (BreakPointUpdateFlag.HasChanged()) {
        BreakPointUpdateFlag.Reset();
        iot->PostJson("/property/breakpoint");
    }

    CleanMapPathFlag = false;
}

int main(int argc, char *argv[]) {
    BaseIot *iot = new IOT_TYPE();
    EventBus evb(NULL, -1, NULL, NULL); // 监听所有事件
    uint8_t event_buffer[1024];

    iot->SetNewCtrlMsgCallback(IotControlCallBack, iot);

    while (1) {
        int32_t recv_len = evb.WaitEvent(event_buffer, sizeof(event_buffer), 1000);
        if (recv_len > 0) {
            EvMsg msg(event_buffer, recv_len);
            if (msg.valid) {
                LOGD("msg.id:%d,msg.from:%s,msg.data_len:%d", msg.id, msg.from, msg.data_len);
                switch (msg.id) {
                case EV_WIFI_STA_CONNECTED_SUCCESS:
                    IsWifiStaConnected = true;
                    SystemUtils::GetIp(IpAddress, WIFI_NETWORK_INTERFACE, sizeof(IpAddress));
                    iot->Set("/property/sta_ip_addr", IpAddress);
                    LOGI("ip:%s\nget wifi connect event\n", IpAddress);
                    break;
                case EV_WIFI_STA_CONNECTED_FAIL:
                case EV_WIFI_STA_DISCONNECTED:
                    IsWifiStaConnected = false;
                    IsWifiApConnected = false;
                    LOGI("get wifi disconnect event\n");
                    break;
                case EV_BT_DISTRIBUTION_NETWORK:
                    IsWifiStaConnected = false;
                    IsWifiApConnected = false;
                    BtConnectedFlag = true;
                    LOGI("get blufi distribution network event\n");
                    break;
                case EV_WIFI_AP_CREATE_SUCCESS:
                    IsWifiApConnected = true;
                    LOGI("get wifi ap event\n");
                    break;
                case EV_BT_CONNECTED:
                    BleConnectedFlag = true;
                    LOGI("get bt event connect\n");
                    break;
                case EV_BT_DISCONNECTED:
                    BleConnectedFlag = false;
                    LOGI("get bt event disconnect\n");
                    break;
                case EV_BT_USER_ID:
                    HasBtUserId = true;
                    UserId = *((int32_t *)msg.data);
                    LOGI("get user id event , id = %ld\n", UserId);
                    break;
                case EV_LOCATION_PATH_UPDATA:
                    CurrentPose = *((Pose3D *)msg.data);
                    PoseUpdateFlag = true;
                    break;
                case EV_MAP_IOT_UPLOAD:
                    MapUpdateFlag = true;
                    LOGI("iot_map_update\n");
                    break;
                case EV_MS_UPDATA: // 割草机工作状态发生变化
                    CurrentMowStatus = (MowStatus) * ((uint8_t *)msg.data);
                    iot->Set("/property/mode", ModeStrings[CurrentMowStatus]);
                    iot->PostJson("/property/mode");
                    if (CurrentMowStatus == MS_SHUTDOWN) {
                        iot->Set("/property/ota_status/ota_state", "failed");
                        iot->PostJson("/property/ota_status");
                    }
                    LOGI("get ms_state change, cur_state = %ld\n", CurrentMowStatus);
                    break;
                case EV_BREAKPOINT_POS_DATA_UPLOAD: {
                    BreakPointData *ptr = (BreakPointData *)msg.data;
                    int32_t x = (int32_t)(ptr->x * 1000);
                    int32_t y = (int32_t)(ptr->y * 1000);
                    int32_t ratio = (int32_t)(ptr->ratio / 100);
                    LOGI("get EV_BREAKPOINT_POS_DATA_UPLOAD, = %f,%f,%f,%f,%f\n", ptr->x, ptr->y, ptr->ratio, ptr->precision, ptr->radius);
                    BreakPointUpdateFlag = true;
                    if (x || y || (ratio != 100 && ratio != 0)) { // 坐标(0,0)无效或者断电为100%
                        iot->Set("/property/breakpoint/x", x);
                        iot->Set("/property/breakpoint/y", y);
                        iot->Set("/property/breakpoint/ratio", ratio);
                        iot->Set("/property/breakpoint/state", true);                                // 保持该状态上传，直至收到（0，0）后更改状态
                        iot->Set("/property/breakpoint/precision", (int32_t)(ptr->precision / 100)); // 用回波幅值来代替比例精度，由基站决定
                        iot->Set("/property/breakpoint/radius", (int32_t)(ptr->radius));
                    } else {
                        iot->Set("/property/breakpoint/x", 0);
                        iot->Set("/property/breakpoint/y", 0);
                        iot->Set("/property/breakpoint/ratio", 0);
                        iot->Set("/property/breakpoint/state", false); // 保持该状态上传，直至收到（0，0）后更改状态
                        iot->Set("/property/breakpoint/precision", 0); // 用回波幅值来代替比例精度，由基站决定
                        iot->Set("/property/breakpoint/radius", 0);
                    }
                } break;
                case EV_FIRMWARE_UPGRADE_START:
                case EV_OTA_FIRMWARE_START:
                    LOGI("publish ota start\n");
                    OtaRunningFlag = true;
                    iot->Set("/property/ota_status/ota_state", "downloading");
                    iot->Set("/property/mode", "ota");
                    iot->PostJson("/property/mode");
                    break;
                case EV_OTA_FIRMWARE_UPGRADING: {
                    *(msg.data + 4) = 0; // add string end sprintf(showstr, "C-%02d", progress);
                    OtaProgress = atoi((const char *)(msg.data + 2));
                } break;
                case EV_FIRMWARE_UPGRADE_DONE:
                    LOGI("publish ota success\n");
                    iot->Set("/property/ota_status/ota_state", "success");
                    iot->Set("/property/mode", "idle");
                    iot->PostJson("/property/mode");
                    break;
                case EV_FIRMWARE_UPGRADE_FAIL:
                    LOGI("publish ota failed\n");
                    iot->Set("/property/ota_status/ota_state", "failed");
                    iot->Set("/property/mode", "idle");
                    iot->PostJson("/property/mode");
                    break;
                case EV_SEND_ERRORSTR:
                    ErrorCode = *((int32_t *)msg.data);
                    break;
                //case EV_NAVI_BUILD_MAP: // 正在建图的时候，不发路径
                //    EnableUploadPath = false;
                    break;
                case EV_CHARGER_LOCATION:
                    LOGI("build map and get charger station\n");
                    CurrentPose = *((Pose3D *)msg.data);
                    EnableUploadPath = true;
                    CleanMapPathFlag = true;
                    LOGI("clean off and start\n");
                    break;
                case EV_ERROR_CLEARCODE:
                    iot->Set("/property/err_code", 0);
                    LOGI("clear_err_code: 0\n");
                    break;
                default:
                    // 判断是否为app关注的事件
                    for (uint32_t i = 0; i < sizeof(EventCodeList) / sizeof(EV_ID); i++) {
                        if (msg.id == EventCodeList[i]) {
                            EventCode = msg.id;
                            break;
                        }
                    }
                    break;
                }
            } else {
                LOGE("recv event msg incomplete,recv_len:%d,msg.id:%d,msg.from:%s,msg.data_len:%d", recv_len, msg.id, msg.from, msg.data_len);
            }
        }

        UpdateIotData(iot);
        iot->IotLoop();
    }
    return 0;
}