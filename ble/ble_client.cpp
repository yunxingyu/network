#include "ble_client.h"
#include <gatt_service.h>
#include <unistd.h>
// #include "time/date_time.h"
// #include "utils/utils.h"
#include <thread>
#include <wifi_config.h>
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
std::string advertise_name = "LdRobotBle";

GDBusClientAppData ble_init_data;
static bool stateLoopFlag = true;
static bool isConnected = false;
static bool notifySwitch = false;
static int deviceState = STATE_ACTION_INIT;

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
    // int currentState = STATE_ACTION_INIT;
    // static int waitPowerOnDoneTimes = 0;
    // static int waitAcquireNotifyTimes = 0;

    // // 首次启动线程，初始化全局变量状态机
    // setdeviceState(STATE_ACTION_INIT);

    // // Utils::SetThreadName("ble statte");
    // // 后面考虑当连接上后，将线程结束掉：可以基于状态来：断开或者连接上后，重新开启线程
    // while (stateLoopFlag)
    // {
    //     currentState = getdeviceState();

    //     // if (currentState != STATE_ACTION_END)
    //     // {
    //     //     LOGD("status: %d", currentState);
    //     // }

    //     switch (currentState) {
    //         case STATE_ACTION_INIT: {
    //             // 切换到power off状态
    //             setdeviceState(STATE_ACTION_POWER_OFF);
    //             break;
    //         }

    //         case STATE_ACTION_POWER_OFF: {
    //             LOGD("will power off");
    //             // 重新开始的时候复位该标记位
    //             notifySwitch = false;

    //             // 目前通过系统调用的方式，直接用cmd_power的话，有时候会失败
    //             system("hciconfig hci0 down");
    //             // cmd_power(false);

    //             // 切换到power on状态
    //             setdeviceState(STATE_ACTION_POWER_ON);
    //             break;
    //         }

    //         case STATE_ACTION_POWER_ON: {
    //             LOGD("will power on");

    //             // 目前通过系统调用的方式，直接用cmd_power的话，有时候会失败
    //             system("hciconfig hci0 up");
    //             // cmd_power(true);

    //             // 考虑到目前驱动不稳定，打开蓝牙驱动会出现概率性失败的情况：Can't init device hci0: Connection timed out (110)
    //             // 当开启蓝牙驱动的时候，下一个状态为等待驱动成功开启
    //             setdeviceState(STATE_ACTION_WAIT_POWER_ON_DONE);
    //             break;
    //         }

    //         case STATE_ACTION_WAIT_POWER_ON_DONE: {
    //             LOGD("waiting for power on done: %d", waitPowerOnDoneTimes++);
    //             if (waitPowerOnDoneTimes >= 3)
    //             {
    //                 LOGD("cmd operate failed: hciconfig hci0 up, will power on again");
    //                 waitPowerOnDoneTimes = 0;

    //                 // 重启开启扫描
    //                 setdeviceState(STATE_ACTION_POWER_OFF);
    //             }

    //             break;
    //         }

    //         case STATE_ACTION_ADVERTISE_ON: {
    //             LOGD("will advertise on");

    //             // 复位上个状态的计数器
    //             waitPowerOnDoneTimes = 0;

    //             // 设置广播名字：可以考虑单独放到一个case或函数里面
    //             cmd_advertise_name((char *)advertise_name.c_str());

    //             // 开启广播发现
    //             cmd_advertise_discoverable(true);

    //             // 开启广播
    //             cmd_advertise(true);

    //             // 切换到等待连接状态
    //             LOGD("waiting for connecting...");
    //             setdeviceState(STATE_ACTION_CONNECTING);
    //             break;
    //         }

    //         case STATE_ACTION_CONNECTING: {
    //             break;
    //         }

    //         case STATE_ACTION_CONNECTED: {
    //             LOGD("device connected!!!");

    //             // 等待acquire notify
    //             setdeviceState(STATE_ACTION_WAIT_ACQUIRE_NOTIFY);
    //             break;
    //         }

    //         case STATE_ACTION_WAIT_ACQUIRE_NOTIFY: {
    //             // 处理非正常断开的情况
    //             LOGD("waiting for acquire notify: %d", waitAcquireNotifyTimes++);
    //             //TODO，集贤的蓝牙模组连上后打开notify很慢，先延长超时时间，让客户可以测试
    //             if (waitAcquireNotifyTimes >= 60)
    //             {
    //                 LOGD("Although device is connected, but hasn't uuid exchange, will re-start!!!");
    //                 waitAcquireNotifyTimes = 0;

    //                 // 重启开启扫描
    //                 setdeviceState(STATE_ACTION_POWER_OFF);
    //             }

    //             break;
    //         }

    //         case STATE_ACTION_ACQUIRE_NOTIFY: {
    //             LOGD("acquire notify");

    //             // 复位上个状态的计数器
    //             waitAcquireNotifyTimes = 0;

    //             // 进入双向通信状态
    //             setdeviceState(STATE_ACTION_COMMUNICATION);
    //             break;
    //         }

    //         case STATE_ACTION_NOTIFY_ENABLE: {
    //             LOGD("notify enable");
    //             Sleep(1000);
    //             isConnected  = true;
    //             Json::Value send_json;
    //             send_json["is_connect"] = isConnected;
    //             POST_EVENT(TPC_BLE_SERVICE, EVENT_BLE_CONNECT_STATE_CHANGE, send_json);
    //             setdeviceState(STATE_ACTION_COMMUNICATION);

    //             break;
    //         }

    //         case STATE_ACTION_DISCONNECTED: {
    //             LOGD("device disconnected!!!");

    //             isConnected = false;
    //             Json::Value send_json;
    //             send_json["is_connect"] = isConnected;
    //             POST_EVENT(TPC_BLE_SERVICE, EVENT_BLE_CONNECT_STATE_CHANGE, send_json);
    //             // 设备断开后，重启开启扫描
    //             setdeviceState(STATE_ACTION_POWER_OFF);
    //             break;
    //         }

    //         case STATE_ACTION_COMMUNICATION: {
    //             break;
    //         }

    //         case STATE_ACTION_END: {
    //             // 结束loop循环标记
    //             stateLoopFlag = false;
    //             break;
    //         }

    //         default: {
    //             break;
    //         }
    //     }

    //     // 延时1s循环
    //     Sleep(1000);
    // }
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
    // LOGD("Open enable dbus-daemon and bluetoothd");

    int ret = -1;
    // if (FileUtils::FileExist(BLE_OPERATE_SH)) {
    //     std::string str_ble_cmd;

    //     str_ble_cmd = BLE_OPERATE_SH " -o load";
    //     ret = system(str_ble_cmd.c_str());
    //     LOGD("Open %s ret: %d", str_ble_cmd.c_str(), ret);
    //     if (0 == ret) {
    //         // 成功使能驱动后，置位对应标记位
    //         daemon_driver_enable_ = true;
    //     }
    // } else {
    //     LOGD("Open failed: ble_operate.sh");
    // }

    return ret;
}

int32_t BleClient::Close() {
    // LOGD("Close disable dbus-daemon and bluetoothd");

    int ret = -1;
    // if (FileUtils::FileExist(BLE_OPERATE_SH)) {
    //     std::string str_ble_cmd;

    //     str_ble_cmd = BLE_OPERATE_SH " -o unload";
    //     ret = system(str_ble_cmd.c_str());
    //     LOGD("Close %s ret: %d", str_ble_cmd.c_str(), ret);
    //     if (0 == ret) {
    //         // 成功关闭后台驱动后，复位对应标记位
    //         daemon_driver_enable_ = false;
    //     }
    // } else {
    //     LOGD("Close failed: ble_operate.sh");
    // }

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
#include "cJSON.h"
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
// TODO:现在的ipc接口不支持二进制数据，所以收到的数据先进行base64编码，再发给应用
void BleClient::RecvData(const uint8_t *buf, int len) {
    // event can only send
    std::string recv_buf;
    LOGD("len:%d", len);
    for (int i = 0; i < len; i++)
        LOGD("0x%x", buf[i]);
    // if(buf[2]==0x34)
    bluez_slave_send_data(buf, len - 1);
    cJSON *root = cJSON_Parse((const char *)buf);
    // 提取data对象
    cJSON *cmd_item = cJSON_GetObjectItemCaseSensitive(root, "cmd");
    cJSON *data_item = cJSON_GetObjectItemCaseSensitive(root, "data");
    if (!data_item||!cmd_item) {
        LOGD("Data object not found in JSON");
        cJSON_Delete(root);
        return;
    }

    // 从data对象中提取ssid和密码

    cJSON *ssid_item = cJSON_GetObjectItemCaseSensitive(data_item, "ssid");
    cJSON *password_item = cJSON_GetObjectItemCaseSensitive(data_item, "password");
    if (!ssid_item || !password_item) {
        printf("SSID or password not found in data object");
        cJSON_Delete(root);
        return;
    }

    const char *ssid = ssid_item->valuestring;
    const char *password = password_item->valuestring;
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
    int result = system(command);
    if (result != 0) {
        LOGD("Command execution failed");
    } else {
        LOGD("WiFi configuration command executed successfully");
    }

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
