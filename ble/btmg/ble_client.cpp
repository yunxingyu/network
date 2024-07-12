#include "ble_client.h"
#include "cJSON.h"
#include "event_bus.h"
#include "file_utils.h"
#include "ld_log.h"
#include <bt_manager.h>
#include <errno.h>
#include <fcntl.h>
#include <fstream>
#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include "jsoncpp/json/json.h"
#include <sstream>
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

static EventBus evb;
static void bt_gatt_connection_cb(char *addr, gatts_connection_event_t event, int err) {
    if (event == BT_GATT_CONNECTION) {
        BLE_CLIENT->UpdateConnected(true);
        evb.SendEvent(EV_BT_CONNECTED);
        LOGD("gatt server Connected: %s", addr);

    } else if (event == BT_GATT_DISCONNECT) {
        BLE_CLIENT->UpdateConnected(false);
        evb.SendEvent(EV_BT_DISCONNECTED);
        LOGD("gatt server Disconnected: %s", addr);

    } else {
        LOGD("gatt server event unkown.");
    }
}

static void bt_gatt_char_write_request_cb(gatts_char_write_req_t *char_write) {
    int ret = 0;

#if TEST_BLE_RATE
    uint8_t read_buf[512];
    const int LOOP = 1000;
    static unsigned long int start_ms, end_ms = 0;
    struct timeval tv;

    if ((char_write->trans_id % LOOP) == 1) {
        gettimeofday(&tv, NULL);
        start_ms = tv.tv_sec * 1000 + tv.tv_usec / 1000;
    } else if ((char_write->trans_id % LOOP) == 0) {
        gettimeofday(&tv, NULL);
        end_ms = tv.tv_sec * 1000 + tv.tv_usec / 1000;
        BTMG_INFO("speed: %.2f KB/S", char_write->value_len * (LOOP - 1) * 1.0f / 1024 / (end_ms - start_ms) * 1000);
        memset(read_buf, 0, sizeof(read_buf));
        memcpy(read_buf, char_write->value, char_write->value_len);
        BTMG_INFO("attr_handle: 0x%04x, tran_id: %d, len: %d\n%s", char_write->attr_handle,
                  char_write->trans_id, char_write->value_len, read_buf);
    }
#else
    if (char_write) {
        BTMG_INFO("write need rsp: %d", char_write->need_rsp);
        BTMG_INFO("attr_handle: 0x%04x, tran_id: %d, len: %d", char_write->attr_handle, char_write->trans_id, char_write->value_len);
        bt_manager_hex_dump((char *)" ", 20, (unsigned char *)char_write->value, char_write->value_len);
    }
#endif
    BLE_CLIENT->RecvData((uint8_t *)char_write->value, char_write->value_len);
    if (char_write->need_rsp) {
        gatts_write_rsp_t data;
        data.trans_id = char_write->trans_id;
        data.attr_handle = char_write->attr_handle;
        data.state = BT_GATT_SUCCESS;
        ret = bt_manager_gatt_server_send_write_response(&data);
        if (ret != 0) {
            LOGE("send write response failed!\n");

        } else {
            LOGD("send write response success!\n");
        }
    }
}

// 工作模式：0：未知；1：从模式；2：主模式；3：回环模式
// static int work_mode = 0;

// 服务UUID
#define LD_NET_CFG_BLUEZ_SERVICE_UUID "0000FFF0-0000-1000-8000-00805f9b34fb"
#define LD_NET_CFG_NOTIFY_UUID "0000FFF1-0000-1000-8000-00805f9b34fb" // APP 通过该 Characteristic 下发指令
#define LD_NET_CFG_WRITE_UUID "0000FFF2-0000-1000-8000-00805f9b34fb"  // 设备通过该 Characteristic 上报响应
#define LD_BLE_LOG "/tmp/mp_data/logs/ble.log"

std::string service_uuid = LD_NET_CFG_BLUEZ_SERVICE_UUID;
std::string notify_uuid = LD_NET_CFG_NOTIFY_UUID;
std::string write_uuid = LD_NET_CFG_WRITE_UUID;

static btmg_callback_t *bt_callback = NULL;
///////////////////////// 以下是全局函数：蓝牙状态机相关处理函数 /////////////////////////

BleClient *BleClient::instance_ = nullptr;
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
    int ret = Init();
    if (0 != ret) {
        LOGE("Init btmg fali ret:%d", ret);
        return ret;
    }
    Start();
    return 0;
}

int32_t BleClient::Close() {
    Stop();
    bt_gatt_server_deinit();
    system("/etc/bluetooth/bt_init.sh stop");
    bt_manager_deinit(bt_callback);
    btmg_log_stop();
    // btmg_dev_list_free(discovered_devices);
    return 0;
}

void BleClient::UpdateConnected(bool connect_flag) {
    connect_flag_ = connect_flag;
    if (!connect_flag) {
        broadcast_flag_ = true;
    }
    last_heart_time_ms = NowMs();
}

bool BleClient::IsConnected(void) const {
    return connect_flag_;
}

bool BleClient::Init() {
    if (connect_flag_ == true) {
        connect_flag_ = false;
    }
    if (FileUtils::CreateEmptyFile(LD_BLE_LOG) == false) {
        LOGE("CreateEmptyFile %s fail", LD_BLE_LOG);
    }
    // btmg_set_debug_level(MSG_DEBUG);//(MSG_EXCESSIVE);
    btmg_set_log_file_path((char *)(LD_BLE_LOG));
    if (bt_manager_preinit(&bt_callback) != 0) {
        LOGE("bt preinit failed!\n");
        return -1;
    }

    // if (profile == 0) {
    bt_manager_set_default_profile(true);
    // } else {
    //     bt_manager_enable_profile(profile);
    // }

    // bt_manager_enable_profile(BTMG_GATT_SERVER_ENABLE)

    /* bt gatt callback*/
    bt_gatt_server_register_callback(bt_callback);

    bt_callback->btmg_gatt_server_cb.gatts_connection_event_cb = bt_gatt_connection_cb;
    bt_callback->btmg_gatt_server_cb.gatts_char_write_req_cb = bt_gatt_char_write_request_cb;

    if (bt_manager_init(bt_callback) != 0) {
        printf("bt manager init failed.\n");
        return -1;
    }

    btmg_dev_list_new();

    system("/etc/bluetooth/bt_init.sh ble_start");
    /*gatt server*/
    bt_gatt_server_init();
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
        sn = "c202306080000001";
        LOGE("Failed to find 'sn' field in the JSON or it's not a string.\n");
    }
   
    std::string ble_advertise_name = CreatBleAdName();
    char ble_name_chr[16] = {0};
    snprintf(ble_name_chr, 16, "MOWER_%s", ble_advertise_name.c_str() + 8);
    LOGI("ble_ad_name:%s", ble_name_chr);

    bt_set_adv_data(ble_name_chr,0xfff1);
    bt_set_scan_rsp((char *)sn.c_str(),0xff);
    return 0;
}

bool BleClient::Start() {
    if (!thread_flag_) {
        LOGD("ble start");
        thread_flag_ = true;
        broadcast_thread_ = std::thread(std::bind(&BleClient::BroadcastThread, this));
    }
    return true;
}

void BleClient::BroadcastThread(void) {
    broadcast_flag_ = true;
    LOGD("start broadcast thread thread_flag_:%d, connect_flag_:%d, broadcast_flag_:%d", thread_flag_, connect_flag_, broadcast_flag_);
    while (thread_flag_) {
        if (!connect_flag_ && broadcast_flag_) {
            int ret = bt_manager_le_enable_adv(true);
            if (ret) {
                LOGE("Broadcast btmg failed ret:%d ", ret);
            } else {
                broadcast_flag_ = false;
                LOGD("Broadcast btmg success");
            }
        }

        if (connect_flag_ == true && NowMs() - last_heart_time_ms >= 31000) {
            LOGW("app ble communication error");
            last_heart_time_ms = NowMs();
            // UpdateConnected(false);
        }

        SleepMs(1000);
    }
}

bool BleClient::Stop() {
    if (thread_flag_) {
        LOGD("ble stop");
        thread_flag_ = false;
        if (broadcast_thread_.joinable()) {
            broadcast_thread_.join();
        }
    }
    return true;
}

void BleClient::RecvData(const uint8_t *buf, int len) {
    LOGD("buf:%s, len:%d", buf, len);
    int32_t ret = BASECOMPONENT->ParseCmd((const char *)buf);
    int32_t logic_ret = -1;
    if (ret == 0) {
        /*需要解锁pin码才接收执行其他指令*/
        LOGD("pin_input_success:%d", pin_input_success);
        pin_input_success = 1;
        if (pin_input_success == 1) {
            logic_ret = BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
            if (strcmp(BASECOMPONENT->cmd_, "ble_state") == 0) { // 心跳包
                last_heart_time_ms = NowMs();
            }
        } else {
            // 解锁pin码
            if (strcmp("pin_input", BASECOMPONENT->cmd_) == 0) {
                pin_input_success = BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
                logic_ret = pin_input_success;
            }
        }

        LOGD("logic_ret:%d, pin_input_success:%d",logic_ret, pin_input_success);
        if (logic_ret != 0 && strcmp(BASECOMPONENT->cmd_, "ctl_mapping") != 0) {    // response
            cJSON *state = cJSON_GetObjectItem(BASECOMPONENT->response_json_, "state");
            cJSON *reported = cJSON_GetObjectItem(state, "reported");
            cJSON *res_cmd_node = cJSON_GetObjectItem(reported, "cmd");
            cJSON *res_state_node = cJSON_GetObjectItem(reported, "state");
            cJSON_SetValuestring(res_cmd_node, BASECOMPONENT->cmd_);
            cJSON_SetNumberValue(res_state_node, logic_ret);
            if (cJSON_PrintPreallocated(BASECOMPONENT->response_json_, (char *)BASECOMPONENT->cmd_data_buffer_, CMD_DATA_BUF_SIZE, 0)) {
                int ret = SendData((char *)BASECOMPONENT->cmd_data_buffer_, strlen(BASECOMPONENT->cmd_data_buffer_));
                if (ret) {
                    LOGE("SendData send failed ret:%d", ret);
                }
            }
        }
    }
}
/**
 * @brief 配网成功与否的反馈
 * @param num
 * @param sn
 */
void BleClient::SendConnectSrting(uint32_t num, const char *property, const char *data, const char *info) {
    char *str_post = NULL;
    cJSON *cjson_ack_head = cJSON_CreateObject();
    cJSON *cjson_ack_state = cJSON_CreateObject();
    cJSON *cjson_ack_report = cJSON_CreateObject();
    cJSON *cjson_ack_data = cJSON_CreateObject();
    cJSON_AddStringToObject(cjson_ack_data, property, data);
    cJSON_AddNumberToObject(cjson_ack_data, "state", num);
    if (info != NULL) {
        cJSON_AddStringToObject(cjson_ack_data, "info", info);
    }
    cJSON_AddStringToObject(cjson_ack_report, "cmd", "distribution_net");
    cJSON_AddItemToObject(cjson_ack_report, "data", cjson_ack_data);
    cJSON_AddItemToObject(cjson_ack_state, "reported", cjson_ack_report);
    cJSON_AddItemToObject(cjson_ack_head, "state", cjson_ack_state);
    str_post = cJSON_Print(cjson_ack_head);
    cJSON_Delete(cjson_ack_head);
    LOGI("response distribution_net:\n%s", str_post);
    int ret = SendData((char *)str_post, strlen(str_post));
    if (ret) {
        LOGE("SendData send failed ret:%d", ret);
    }
    cJSON_free(str_post);
}

int32_t BleClient::SendData(char *p_data, int p_data_len) {
    if (p_data == NULL || p_data_len > 238) {
        LOGD("p_data_len:%d", p_data_len);
        return 0;
    }
    ble_mutex_.lock();
    LOGD("len: %d, SendData: \n%s", p_data_len, p_data);

    // 转换为16进制发送
    // bluez_slave_send_data(p_data, p_data_len);
    int ret = bt_send_notify(0x0010, p_data, p_data_len);
    // int ret = bt_send_indication(0x0010, p_data, p_data_len);  // 需要应答
    if (ret) {
        LOGE("bt_send_notify send failed ret:%d", ret);
    }
    ble_mutex_.unlock();
    return ret;
}


void BleClient::StartBuildMap() {
    if (build_map_thread_status_ == false) {
        LOGD("BleClient::StartBuildMap");
        build_map_thread_status_ = true;
        build_map_thread_ = std::thread(std::bind(&BleClient::BuildMapThread, this));
    }
}

void BleClient::StopBuildMap() {
    if (build_map_thread_status_) {
        LOGD("BleClient::StopBuildMap");
        build_map_thread_status_ = false;
        if (build_map_thread_.joinable()) {
            build_map_thread_.join();
        }
    }
}

bool BleClient::PushPath() {
    static uint32_t last_start_pos = 0;
    static uint32_t last_send_pos = 0;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }
    uint32_t cur_total_pos = mow_path_.path_len;
    if (SHM_PATH->GetPathPoint(BLE_SEND_CUR_PATH_POINT_NUM, mow_path_) == false) {
        return false;
    }
    if (last_start_pos + last_send_pos == cur_total_pos) {
        return false;   // 数据没有更新
    }
    // 计算起始点位在总点位中的排序 = 获取全部路径点 - 发送路径点个数，小于12点位，从0开始发
    uint32_t cur_start_pos = (cur_total_pos <= BLE_SEND_CUR_PATH_POINT_NUM) ? 0 : cur_total_pos - mow_path_.path_len;
    if (last_start_pos != 0 && last_start_pos == cur_start_pos) {
        return false; // 数据没更新
    }
    LOGI("last_start_pos:%d, last_send_pos:%d, cur_start_pos:%d, cur_send_pos:%d", last_start_pos, last_send_pos, cur_start_pos, mow_path_.path_len);

    last_start_pos              = cur_start_pos;
    last_send_pos               = mow_path_.path_len;
    uint32_t headlen            = sizeof(ble_data_head);
    uint32_t datalen            = mow_path_.path_len * sizeof(Point2D);
    app_data_head.header_len    = headlen;
    app_data_head.data_len      = datalen;
    app_data_head.total_pos     = mow_path_.path_len;
    app_data_head.start_pos     = cur_start_pos;
    LOGI("%d, %d, %d, %d", app_data_head.header_len, app_data_head.data_len, app_data_head.total_pos, app_data_head.start_pos);
    
    global_buffer.clear();
    global_buffer.resize(headlen + datalen);
    memcpy(global_buffer.data(), &app_data_head, headlen);
    memcpy(global_buffer.data() + headlen, mow_path_.path_points.data(), datalen);
    LOGI("send path: headlen:%d start_pos:%d, total_pos:%d, datalen:%d, totallen:%d", headlen, app_data_head.start_pos, app_data_head.total_pos, datalen, headlen + datalen);

    if (SendData((char *)(global_buffer.data()), headlen + datalen) != 0) {
        LOGE("send path failed");
        return false;
    }

    return true;
}

void BleClient::BuildMapThread() {
    uint64_t last_send_path_time = 0;
    uint64_t cur_time = NowMs();

    LOGI("build map start");

    while (build_map_thread_status_) {
        cur_time = NowMs();
        if (cur_time - last_send_path_time >= 1000) {
            PushPath();
            last_send_path_time = cur_time;
        }
    }
}