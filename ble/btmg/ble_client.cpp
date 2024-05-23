#include "ble_client.h"
#include "cJSON.h"
#include "event_bus.h"
#include "ld_log.h"
#include <bt_manager.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "bt_dev_list.h"
#include "bt_log.h"
#include "gatt_server.h"

#define BLE_OPERATE_SH "../scripts/load_ble_env.sh"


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
bool isconnected = false;
static EventBus Evb;
static btmg_callback_t *bt_callback = NULL;
///////////////////////// 以下是全局函数：蓝牙状态机相关处理函数 /////////////////////////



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
    
}

int32_t BleClient::Open() {
    return 0;
}

int32_t BleClient::Close() {

    return 0;
}
bool BleClient::IsConnected(){
    return isconnected;
}
bool BleClient::Init() {
    // btmg_set_log_file_path("/tmp/btmg.log");
    if (bt_manager_preinit(&bt_callback) != 0) {
        printf("bt preinit failed!\n");
        return -1;
    }

    // if (profile == 0) {
        bt_manager_set_default_profile(true);
    // } else {
    //     bt_manager_enable_profile(profile);
    // }
   

    /* bt gatt callback*/
    bt_gatt_server_register_callback(bt_callback);

    if (bt_manager_init(bt_callback) != 0) {
        printf("bt manager init failed.\n");
        return -1;
    }

    btmg_dev_list_new();

    system("/etc/bluetooth/bt_init.sh ble_start");
    /*gatt server*/
    bt_gatt_server_init();
    

    return 0;
}

bool BleClient::Start() {
    
    return true;
}

bool BleClient::Stop() {
    
    return true;
}


void BleClient::RecvData(const uint8_t *buf, int len) {
    // int32_t ret = BASECOMPONENT->ParseCmd((const char *)buf);
    // int32_t logic_ret = -1;
    // if (ret == 0) {
    //     //BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
    //     /*需要解锁pin码才接收执行其他指令*/
    //     if (pin_input_success != 1) {
    //         if (strcmp("pin_input", BASECOMPONENT->cmd_) == 0) {
    //             pin_input_success = BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
    //             logic_ret = pin_input_success;
    //         }
    //     } else {
    //         logic_ret = BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
    //     }
    //     if (logic_ret != 0 && strcmp(BASECOMPONENT->cmd_,"ctl_mapping")!=0) {
    //         cJSON *state = cJSON_GetObjectItem(BASECOMPONENT->response_json_, "state");
    //         cJSON *reported = cJSON_GetObjectItem(state, "reported");
    //         cJSON *res_cmd_node = cJSON_GetObjectItem(reported, "cmd");
    //         cJSON *res_state_node = cJSON_GetObjectItem(reported, "state");
    //         cJSON_SetValuestring(res_cmd_node, BASECOMPONENT->cmd_);
    //         cJSON_SetNumberValue(res_state_node, logic_ret);
    //         if (cJSON_PrintPreallocated(BASECOMPONENT->response_json_, (char *)BASECOMPONENT->cmd_data_buffer_, CMD_DATA_BUF_SIZE, 0))
    //             bluez_slave_send_data((uint8_t *)BASECOMPONENT->cmd_data_buffer_, strlen(BASECOMPONENT->cmd_data_buffer_));
    //     }
    // }
   
    
}
/**
 * @brief 配网成功与否的反馈
 * @param num
 * @param sn
 */
void BleClient::SendConnectSrting(uint32_t num, const char *property,const char* data,const char* info) {
    // char *str_post = NULL;
    // cJSON *cjson_ack_head = cJSON_CreateObject();
    // cJSON *cjson_ack_state = cJSON_CreateObject();
    // cJSON *cjson_ack_report = cJSON_CreateObject();
    // cJSON *cjson_ack_data = cJSON_CreateObject();
    // cJSON_AddStringToObject(cjson_ack_data, property, data);
    // cJSON_AddNumberToObject(cjson_ack_data, "state", num);
    // if (info != NULL)
    //     cJSON_AddStringToObject(cjson_ack_data, "info", info);
    // cJSON_AddStringToObject(cjson_ack_report, "cmd", "distribution_net");
    // cJSON_AddItemToObject(cjson_ack_report, "data", cjson_ack_data);
    // cJSON_AddItemToObject(cjson_ack_state, "reported", cjson_ack_report);
    // cJSON_AddItemToObject(cjson_ack_head, "state", cjson_ack_state);
    // str_post = cJSON_Print(cjson_ack_head);
    // cJSON_Delete(cjson_ack_head);
    // LOGI("%s", str_post);
    // bluez_slave_send_data((uint8_t *)str_post, strlen(str_post));
    // cJSON_free(str_post);
}
int32_t BleClient::SendData(const uint8_t *p_data, uint16_t p_data_len) {
    // if (p_data == NULL) {
    //     LOGE("SendData: data point is null!!!");
    //     return -1;
    // }

    // LOGD("SendData: %s, len: %d", p_data, p_data_len);

    // // 转换为16进制发送
    // bluez_slave_send_data(p_data, p_data_len);

    // return p_data_len;
    return 0;
}
