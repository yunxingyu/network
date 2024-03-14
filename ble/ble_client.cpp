#include "ble_client.h"
#include "cJSON.h"
#include "event_bus.h"
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <file_utils.h>
#include <gatt_service.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <wifi_config.h>
#define BLE_OPERATE_SH "../../load_ble_env.sh"
typedef enum {
    STATE_ACTION_INIT = 0,
    STATE_ACTION_POWER_OFF,
    STATE_ACTION_POWER_ON,
    STATE_ACTION_WAIT_POWER_ON_DONE,
    STATE_ACTION_ADVERTISE_ON,
    STATE_ACTION_ADVERTISE_OFF,
    STATE_ACTION_CONNECTING,
    STATE_ACTION_CONNECTED,
    STATE_ACTION_WAIT_ACQUIRE_NOTIFY,
    STATE_ACTION_ACQUIRE_NOTIFY,
    STATE_ACTION_NOTIFY_ENABLE,
    STATE_ACTION_COMMUNICATION,
    STATE_ACTION_DISCONNECTED,
    STATE_ACTION_END
} work_state;

// 工作模式：0：未知；1：从模式；2：主模式；3：回环模式
// static int work_mode = 0;

// 服务UUID
#define LD_NET_CFG_BLUEZ_SERVICE_UUID "0000FFF0-0000-1000-8000-00805f9b34fb"
#define LD_NET_CFG_NOTIFY_UUID "0000FFF1-0000-1000-8000-00805f9b34fb" // APP 通过该 Characteristic 下发指令
#define LD_NET_CFG_WRITE_UUID "0000FFF2-0000-1000-8000-00805f9b34fb"  // 设备通过该 Characteristic 上报响应

std::string service_uuid = LD_NET_CFG_BLUEZ_SERVICE_UUID;
std::string notify_uuid = LD_NET_CFG_NOTIFY_UUID;
std::string write_uuid = LD_NET_CFG_WRITE_UUID;
// 蓝牙广播名字
std::string advertise_name = "MOWER_SN0_527";

GDBusClientAppData ble_init_data;
static bool stateLoopFlag = true;
static bool isConnected = false;
static bool notifySwitch = false;
static int deviceState = STATE_ACTION_INIT;
static EventBus Evb;
///////////////////////// 以下是全局函数：蓝牙状态机相关处理函数 /////////////////////////
std::string Hex2String(uint8_t *buf, int len, std::string delim) {
    const char *zEncode = "0123456789ABCDEF";
    int i = 0;
    std::string retStr = "";
    for (i = 0; i < len; i++) {
        retStr += zEncode[(buf[i] >> 4) & 0xf];
        retStr += zEncode[(buf[i]) & 0xf];
        if (i < (len - 1)) {
            retStr += delim;
        }
    }
    return retStr;
}

void setdeviceState(int status) {
    deviceState = status;
}

int getdeviceState() {
    return deviceState;
}

static void bleStateLoop() {
    // 之前是别的平台蓝牙不稳定，所以加了个状态机来同步蓝牙状态
}

static void client_ready(GDBusClient *client, void *user_data) {
    LOGD("ble init done");
    // 初始化完成后，开启状态机线程循环
    std::thread scanConnectHandle = std::thread(bleStateLoop);
    scanConnectHandle.detach();
}

static void client_connect(GDBusClient *client, void *user_data) {
    int flag = *(int *)user_data;
    LOGD("client_connect: %d", flag);
    setdeviceState(STATE_ACTION_CONNECTED);
}

static void notify_property_switch(GDBusClient *client, void *user_data) {
    int flag = *(int *)user_data;
    LOGD("notify_switch: %d", flag);
    notifySwitch = flag;

    if (flag) {
        // 一些特殊情况下：没有收到connected事件，直接进入了notify状态，居然能收到通知变化，说明已经能通信了，置位状态机为 STATE_ACTION_NOTIFY_ENABLE
        setdeviceState(STATE_ACTION_NOTIFY_ENABLE);
    } else {
        isConnected = false;
    }
}

static void property_changed(const char *interface, const char *name, int value) {
    gboolean yes = (TRUE == value);

    LOGD("property_changed(): on interface %s: %s%s\n", interface,
         name, (-1 == value) ? "" : ((TRUE == value) ? ": yes" : ": no"));

    if (!strcmp(interface, "org.bluez.Device1")) {
        if (!strcmp(name, "ServicesResolved") && yes) {
            setdeviceState(STATE_ACTION_ACQUIRE_NOTIFY);
        }

        // Device has connected or disconnected.
        if (!strcmp(name, "Connected")) {
            if (yes) {
                setdeviceState(STATE_ACTION_CONNECTED);
            } else {
                setdeviceState(STATE_ACTION_DISCONNECTED);
            }
        }
    } else if (!strcmp(interface, "org.bluez.Adapter1")) {
        // 当驱动成功打开后，再开启广播
        if (!strcmp(name, "Powered") && yes)
            setdeviceState(STATE_ACTION_ADVERTISE_ON);

        // else if (!strcmp(name, "Discovering") && !yes)
        //     setdeviceState(SCAN_STOPPED);
    }
}

void recv_callback(const uint8_t *buf, int len) {
    BLE_CLIENT->RecvData(buf, len);
}

///////////////////////// 以下是BleClient类相关函数 /////////////////////////
BleClient::BleClient() {
    InitEventMap();
}

BleClient::~BleClient() {
}

// 单例模式
BleClient *BleClient::GetInstance() {
    static BleClient instance;
    return &instance;
}

void BleClient::InitEventMap() {
    // event_map_ = {
    //     {TPC_BLE_SERVICE, [](BleClient *obj, const std::string &topic, const std::string &event_id, const Json::Value &params) { obj->BleServiceTopicHandler(topic, event_id, params); }},    };
}

// bool BleClient::GetMac(std::string &mac) {
//  int dev_id, sock;
//  char tmp_mac[64] = {"0"};
//  struct hci_dev_info di;
//  memset(&di, 0, sizeof(di));

// // 确保打开蓝牙网口
// system("/usr/bin/hciconfig hci0 up");

// dev_id = hci_get_route(NULL);
// sock = hci_open_dev(dev_id);
// if (sock < 0) {
//     LOGE("GetMac HCI device open failed");
//     return false;
// }

// if (hci_devinfo(dev_id, &di) < 0) {
//     LOGE("GetMac ioctl failed");
//     close(sock);
//     return false;
// }

// // ba2str() 函数是 BlueZ 库中的一个函数，用于将蓝牙地址转换为字符串格式。它位于 bluetooth/bluetooth.h 头文件中，并且可以通过链接 BlueZ 库来使用
// ba2str(&di.bdaddr, (char *)tmp_mac);
// LOGD("GetMac address: %s\n", tmp_mac);

// // 赋值给传参引用
// mac = tmp_mac;

// close(sock);

//      return true;
// }

int32_t BleClient::Open() {
    LOGI("Open enable dbus-daemon and bluetoothd");
    int ret = -1;
    if (FileUtils::FileExist(BLE_OPERATE_SH)) {
        std::string str_ble_cmd;
        str_ble_cmd = BLE_OPERATE_SH " -o load";
        ret = system(str_ble_cmd.c_str());
        LOGD("Open %s ret: %d", str_ble_cmd.c_str(), ret);
        if (0 == ret) {
            // 成功使能驱动后，置位对应标记位
            LOGD("start ok");
            Start();
            system("/usr/bin/hciconfig hci0 up");
            
            const char *sn = "c202306080000001";
            // 定义两个 uint8_t 数组
            const char *advertise_data_strings_[] = { "0x00", "0x00", "0x00", "0x00"};

            // 转换为字符指针数组
            // const char **advertise_data_strings[] = {{"0x02", "0xfe", "0x09"}, {"0x05", "0xee", "0x00", "0x00", "0x00", "0x00"}};

            // 调用函数
            cmd_advertise_data(0xfd, (char **)advertise_data_strings_, 4); // 假设0x03是设备名称的AD Type
            cmd_advertise_name((char *)advertise_name.c_str());
            // cmd_advertise_data(0x09, (char **)advertise_strings, );
            cmd_advertise_manufacturer(0xfe, (char *)sn, 16);

            // 开启广播发现
            cmd_advertise_discoverable(true);

            // 开启广播
            cmd_advertise(true);
        }
    } else {
        LOGD("Open failed: ble_operate.sh");
    }
    return ret;
}

int32_t BleClient::Close() {
    LOGD("Close disable dbus-daemon and bluetoothd");

    int ret = -1;
    if (FileUtils::FileExist(BLE_OPERATE_SH)) {
        std::string str_ble_cmd;

        str_ble_cmd = BLE_OPERATE_SH " -o unload";
        ret = system(str_ble_cmd.c_str());
        LOGD("Close %s ret: %d", str_ble_cmd.c_str(), ret);
        if (0 == ret) {
            // 成功关闭后台驱动后，复位对应标记位
            daemon_driver_enable_ = false;
        }
    } else {
        LOGD("Close failed: ble_operate.sh");
    }

    return ret;
}

bool BleClient::Init() {
    LOGD("Init params");

    // 置位线程运行标记
    slave_thread_flag_ = true;

    // 初始化全局变量
    stateLoopFlag = true;
    isConnected = false;
    notifySwitch = false;
    deviceState = STATE_ACTION_INIT;

    ble_init_data.disconnectCb = nullptr;
    ble_init_data.recvCb = recv_callback;
    ble_init_data.connectCb = client_connect;
    ble_init_data.propertyCb = property_changed;
    ble_init_data.readyCb = client_ready;
    ble_init_data.notifyPropertyCb = notify_property_switch;
    ble_init_data.service_uuid = (char *)service_uuid.c_str();
    ble_init_data.write_uuid = (char *)write_uuid.c_str();
    ble_init_data.notify_uuid = (char *)notify_uuid.c_str();

    return true;
}

bool BleClient::Start() {
    LOGD("Start init ble client");

    // 初始化变量
    Init();

    // 启动线程
    gLoopThread_ = std::thread([&] {
        // Utils::SetThreadName("bluez init");
        bluez_slave_init(ble_init_data);
    });
    // gLoopThread_.detach();

    sleep(1);
    return true;
}

bool BleClient::Stop() {
    LOGD("Stop ble client");
    bluez_slave_uninit();
    if (gLoopThread_.joinable()) {
        LOGD("Stop ble thread");
        gLoopThread_.join();
    }

    // 复位线程运行标记
    slave_thread_flag_ = false;

    // 临时方法，目前遇到的问题是：如果主动stop后，再次开启广播连接上后，不能收发数据，有时候会崩溃，初步怀疑是接口调用资源释放问题
    system("cd /tmp/approm; killall ble_service; ./ble_service &");

    LOGD("Stop end");
    return true;
}

// TODO:现在的ipc接口不支持二进制数据，所以收到的数据先进行base64编码，再发给应用
void BleClient::RecvData(const uint8_t *buf, int len) {
    // event can only send
    std::string recv_buf;
    LOGD("len:%d", len);
    LOGD("%s", (const char *)(buf + 4));
    cJSON *root = cJSON_Parse((const char *)(buf + 4));
    // 提取data对象
    cJSON *cmd_item = cJSON_GetObjectItemCaseSensitive(root, "cmd");
    cJSON *data_item = cJSON_GetObjectItemCaseSensitive(root, "data");
    if (!data_item||!cmd_item) {
        LOGD("Data object not found in JSON");
        cJSON_Delete(root);
        return;
    }
    if (strcmp(cmd_item->valuestring, "distribution_net") == 0) {
        Evb.SendEvent(EV_BT_DISTRIBUTION_NETWORK);
    }

    // 从data对象中提取ssid和密码

    cJSON *ssid_item = cJSON_GetObjectItemCaseSensitive(data_item, "ssid");
    cJSON *password_item = cJSON_GetObjectItemCaseSensitive(data_item, "password");
    cJSON *user_id_item = cJSON_GetObjectItemCaseSensitive(data_item, "user_id");
    if (!ssid_item || !password_item || !user_id_item) {
        printf("SSID or password not found in data object");
        cJSON_Delete(root);
        return;
    }

    const char *ssid = ssid_item->valuestring;
    const char *password = password_item->valuestring;
    int32_t user_id = user_id_item->valueint;
    if (user_id) {
        Evb.SendEvent(EV_BT_USER_ID, (uint8_t *)&user_id, sizeof(int32_t));
    }
    WIFICONFIG->Connect2Ap(ssid, password);
    // 构建并执行命令
    char command[256];
    snprintf(command, sizeof(command), "/data/bin/wifi_config -m sta -s %s -p %s", ssid, password);
    LOGD("Executing command:%s", command);
    // 检查wpa_supplicant进程是否在运行
    // pid_t wpa_pid = fork();
    // if (wpa_pid == 0) {
    //     // 子进程执行ps命令并检查wpa_supplicant
    //     execlp("ps", "ps", "aux", "|", "grep", "wpa_supplicant", (char *)NULL);
    //     perror("execlp");
    //     exit(EXIT_FAILURE);
    // } else {
    //     // 父进程等待子进程结束并读取其输出
    //     int status;
    //     waitpid(wpa_pid, &status, 0);
    //     if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
    //         LOGD("wpa_supplicant is running.");

    //         // 停止wpa_supplicant进程
    //         // 假设你知道wpa_supplicant的PID，或者使用其他方法来找到它
    //         pid_t wpa_supplicant_pid = 13653;
    //         if (wpa_supplicant_pid > 0) {
    //             if (kill(wpa_supplicant_pid, SIGTERM) != 0) {
    //                 perror("kill");
    //                 return;
    //             }
    //             LOGD("Sent SIGTERM to wpa_supplicant.");

    //             // 等待进程退出或超时
    //             sleep(2); // 等待一段时间让wpa_supplicant优雅退出
    //             if (kill(wpa_supplicant_pid, 0) == 0) {
    //                 LOGD("wpa_supplicant did not exit, killing it forcibly.");
    //                 if (kill(wpa_supplicant_pid, SIGKILL) != 0) {
    //                     perror("kill");
    //                     return;
    //                 }
    //             }
    //         }
    //     } else {
    //         LOGD("wpa_supplicant is not running.");
    //     }
    // }

    // // 删除/var/run/wpa_supplicant/wlan0文件
    // if (remove("/var/run/wpa_supplicant/wlan0") != 0) {
    //     perror("remove");
    //     return;
    // }
    // LOGD("/var/run/wpa_supplicant/wlan0 deleted.");
    // int result = system(command);
    // if (result != 0) {
    //     LOGD("Command execution failed");
    // } else {
    //     LOGD("WiFi configuration command executed successfully");
    // }

    // 清理cJSON对象
    cJSON_Delete(root);
    // recv_buf = base64Encode((unsigned char *)buf, len);

    // Json::Value send_json;
    // send_json["data"] = recv_buf;
    // POST_EVENT(TPC_BLE_SERVICE, EVENT_BLE_SERVICE_FORWARD_RECV_DATA, send_json);

    // // task_manager处于手动模式下(产测模式), pass through
    // PARAMOP->GetString(HID_TASK_MANAGER, "work_mode", task_manager_run_mode_);
    // if (task_manager_run_mode_ == "manual_mode") {
    //     LOGD("directly forward data in manual_mode");
    //     SendData(buf, len);
    // }
}
/**
 * @brief 配网成功与否的反馈
 * @param num
 * @param sn
 */
void BleClient::SendConnectSrting(uint32_t num, const char *sn) {
    char *str_post = NULL;
    cJSON *cjson_ack_head = cJSON_CreateObject();
    cJSON_AddStringToObject(cjson_ack_head, "sn", sn);
    cJSON_AddNumberToObject(cjson_ack_head, "state", num);
    str_post = cJSON_Print(cjson_ack_head);
    cJSON_Delete(cjson_ack_head);
    LOGI("%s", str_post);
    bluez_slave_send_data((uint8_t *)str_post, strlen(str_post));
    cJSON_free(str_post);
}
int32_t BleClient::SendData(const uint8_t *p_data, uint16_t p_data_len) {
    if (p_data == NULL) {
        LOGE("SendData: data point is null!!!");
        return -1;
    }

    LOGD("SendData: %s, len: %d", p_data, p_data_len);

    // 转换为16进制发送
    std::string send_buf = Hex2String((uint8_t *)p_data, p_data_len, " ");
    bluez_slave_send_data(p_data, p_data_len);

    return p_data_len;
}
