#include "ble_client.h"
#include "cJSON.h"
#include "event_bus.h"
#include "jsoncpp/json/json.h"
#include "ld_log.h"
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <file_utils.h>
#include <fstream>
#include <gatt_service.h>
#include <sstream>
#include <sys/types.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <wifi_config.h>
#define BLE_OPERATE_SH "../scripts/load_ble_env.sh"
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
bool isconnected = false;
static bool notifySwitch = false;
static int deviceState = STATE_ACTION_INIT;
static EventBus Evb;
///////////////////////// 以下是全局函数：蓝牙状态机相关处理函数 /////////////////////////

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
    isconnected = true;
    Evb.SendEvent(EV_BT_CONNECTED);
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
       // isconnected = false;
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
                Evb.SendEvent(EV_BT_CONNECTED);
                isconnected = true;
                setdeviceState(STATE_ACTION_CONNECTED);
            } else {
                Evb.SendEvent(EV_BT_DISCONNECTED);
                isconnected = false;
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
BleClient *BleClient::instance_= nullptr;
std::mutex BleClient::instance_mutex_;
///////////////////////// 以下是BleClient类相关函数 /////////////////////////
BleClient::BleClient() {
}

BleClient::~BleClient() {
    if (instance_) {
        delete instance_;
        instance_ = nullptr;
    }
}

// 单例模式
BleClient *BleClient::GetInstance() {
    if (instance_ == nullptr) {
        instance_mutex_.lock();
        if (instance_ == nullptr) {
            instance_ = new BleClient();
        }
        instance_mutex_.unlock();
    }
    return instance_;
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
static void StrRTrim(char *strIn, char *strOut) {
    char *charTmp = strIn;
    // delete all ':' is mac str
    while (*charTmp != 0) {
        if (*charTmp != ':')
            *strOut++ = *charTmp;
        charTmp++;
    }
    // delete all '\ ' & '\n'
    charTmp = strOut;
    charTmp = strOut + strlen(strOut) - 1;
    while (*charTmp == ' ' || *charTmp == '\n') {
        *charTmp = 0;
        charTmp--;
    }
}
std::string CreatBleAdName(void) {
    std::string ap_name;
    FILE *fp = popen("hciconfig hci0 | grep 'Address' | awk '{print $3}'", "r");
    if (fp != NULL) {
        char buf[32];
        if (fgets(buf, sizeof(buf), fp) != NULL) // not using while,because right responce length is smaller than buf size
        {
            StrRTrim(buf, (char *)ap_name.c_str());
        }
        pclose(fp);
        fp = NULL;
    }
    return ap_name;
}

void BleClient::SlaveDisconnect(void) {
    cmd_disconn();
}

int32_t BleClient::Open() {
    LOGI("Open enable dbus-daemon and bluetoothd");
    system("killall -9 bluetoothd");
    int ret = -1;
    if (FileUtils::FileExist(BLE_OPERATE_SH)) {
        std::string str_ble_cmd;
        str_ble_cmd = BLE_OPERATE_SH " -o load";
        ret = system(str_ble_cmd.c_str());
        LOGD("Open %s ret: %d", str_ble_cmd.c_str(), ret);
        if (0 == ret) {
            system("/usr/bin/hciconfig hci0 up");
            // 成功使能驱动后，置位对应标记位
            LOGD("start ok");
            Start();

            std::string file_path = "/oem/bin/sys_data/factory/machine_info.json";

            // 读取文件内容
            std::ifstream ifs(file_path);
            if (ifs.fail()) {
                LOGE("Failed to open file:\n ");
            }
            std::ostringstream ss;
            ss << ifs.rdbuf();
            std::string content = ss.str();
            ifs.close();
            // 解析JSON字符串
            Json::Value root;
            Json::Reader reader;
            std::string sn;
            bool parsingSuccessful = reader.parse(content, root);
            if (!parsingSuccessful) {
                LOGE("Failed to parse JSON:%s\n", reader.getFormattedErrorMessages());
            }

            // 提取sn字段的值
            if (root.isMember("sn") && root["sn"].isString()) {
                sn = root["sn"].asString();
                LOGI("Serial Number (SN):%s\n", sn.c_str());
            } else {
                LOGE("Failed to find 'sn' field in the JSON or it's not a string.\n");
            }
            // 定义两个 uint8_t 数组
           // const char *advertise_data_strings_[] = { "0x00", "0x00", "0x00", "0x00"};

            // 转换为字符指针数组
            // const char **advertise_data_strings[] = {{"0x02", "0xfe", "0x09"}, {"0x05", "0xee", "0x00", "0x00", "0x00", "0x00"}};

            // 调用函数
           // cmd_advertise_data(0xfd, (char **)advertise_data_strings_, 4); // 假设0x03是设备名称的AD Type
            std::string ble_advertise_name = CreatBleAdName();
            char ble_name_chr[16] = {0};
            snprintf(ble_name_chr, 16, "MOWER_%s", ble_advertise_name.c_str() + 8);
            LOGI("ble_ad_name:%s", ble_name_chr);
            cmd_advertise_name((char *)ble_name_chr);
            // cmd_advertise_data(0x09, (char **)advertise_strings, );
            cmd_advertise_manufacturer(0xfe, (char *)sn.c_str(), 16);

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
bool BleClient::IsConnected(){
    return isconnected;
}
bool BleClient::Init() {
    LOGD("Init params");

    // 置位线程运行标记
    slave_thread_flag_ = true;

    // 初始化全局变量
    stateLoopFlag = true;
    isconnected = false;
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


void BleClient::RecvData(const uint8_t *buf, int len) {
    int32_t ret = BASECOMPONENT->ParseCmd((const char *)buf);
    int32_t logic_ret = -1;
    if (ret == 0) {
        //BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
        /*需要解锁pin码才接收执行其他指令*/
        if (pin_input_success != 1) {
            if (strcmp("pin_input", BASECOMPONENT->cmd_) == 0) {
                pin_input_success = BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
                logic_ret = pin_input_success;
            }
        } else {
            logic_ret = BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
        }
        if (logic_ret != 0 && strcmp(BASECOMPONENT->cmd_,"ctl_mapping")!=0) {
            cJSON *state = cJSON_GetObjectItem(BASECOMPONENT->response_json_, "state");
            cJSON *reported = cJSON_GetObjectItem(state, "reported");
            cJSON *res_cmd_node = cJSON_GetObjectItem(reported, "cmd");
            cJSON *res_state_node = cJSON_GetObjectItem(reported, "state");
            cJSON_SetValuestring(res_cmd_node, BASECOMPONENT->cmd_);
            cJSON_SetNumberValue(res_state_node, logic_ret);
            if (cJSON_PrintPreallocated(BASECOMPONENT->response_json_, (char *)BASECOMPONENT->cmd_data_buffer_, CMD_DATA_BUF_SIZE, 0))
                bluez_slave_send_data((uint8_t *)BASECOMPONENT->cmd_data_buffer_, strlen(BASECOMPONENT->cmd_data_buffer_));
        }
    }
   
    
}
/**
 * @brief 配网成功与否的反馈
 * @param num
 * @param sn
 */
void BleClient::SendConnectSrting(uint32_t num, const char *property,const char* data,const char* info) {
    char *str_post = NULL;
    cJSON *cjson_ack_head = cJSON_CreateObject();
    cJSON *cjson_ack_state = cJSON_CreateObject();
    cJSON *cjson_ack_report = cJSON_CreateObject();
    cJSON *cjson_ack_data = cJSON_CreateObject();
    cJSON_AddStringToObject(cjson_ack_data, property, data);
    cJSON_AddNumberToObject(cjson_ack_data, "state", num);
    if (info != NULL)
        cJSON_AddStringToObject(cjson_ack_data, "info", info);
    cJSON_AddStringToObject(cjson_ack_report, "cmd", "distribution_net");
    cJSON_AddItemToObject(cjson_ack_report, "data", cjson_ack_data);
    cJSON_AddItemToObject(cjson_ack_state, "reported", cjson_ack_report);
    cJSON_AddItemToObject(cjson_ack_head, "state", cjson_ack_state);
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
    bluez_slave_send_data(p_data, p_data_len);

    return p_data_len;
}
