#include "gatt_service.h"
#include "bt_dev_list.h"
#include "bt_log.h"
#include "stdlib.h"
#include "stdio.h"

#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "file_utils.h"
#include "ld_log.h"
#include "ld_ble_protocol.h"
#include "date_time.h"

GattServer *GattServer::instance_ = nullptr;
std::mutex GattServer::instance_mutex_;
uint16_t GattServer::service_handle = 0;

GattServer *GattServer::GetInstance() {
    if (instance_ == nullptr) {
        instance_mutex_.lock();
        if (instance_ == nullptr) {
            instance_ = new GattServer();
        }
        instance_mutex_.unlock();
    }
    return instance_;
}

GattServer::GattServer() {}

GattServer::~GattServer() {}

void GattServer::Init(char *ble_name_chr, char *ble_broadcast) {
    system("hciconfig hci0 reset");

    if (FileUtils::CreateEmptyFile(LD_BLE_LOG) == true) {   // 蓝牙日志
        LOGD("Create %s ble_log path", LD_BLE_LOG);
        btmg_set_debug_level(MSG_EXCESSIVE);
        btmg_set_log_file_path((char *)(LD_BLE_LOG));
        SleepMs(500);
        system("echo type=4 > /tmp/log_btmg_io");
    }

    bt_manager_preinit(&bt_callback);   // 蓝牙预初使化

    bt_manager_set_default_profile(true);   // 指定使用默认的profile

    // 配置回调函数
    bt_connection_callback_                                     = DefaultBtConnectionCb;
    bt_gatts_add_service_callback_                              = DefaultBtAddSvcMsgCb;
    bt_gatts_add_char_callback_                                 = DefaultBtAddCharMsgCb;
    bt_gatts_add_desc_callback_                                 = DefaultBtAddDescMsgCb;
    bt_gatts_char_read_req_callback_                            = DefaultBtReadMsgCb;
    bt_gatts_char_write_req_callback_                           = DefaultBtWriteRequestCb;
    bt_gatts_desc_read_req_callback_                            = DefaultBtDescReadReqCb;
    bt_gatts_desc_write_req_callback_                           = DefaultBtDescWriteReqCb;
    bt_gatts_send_indication_callback_                          = DefaultBtSendIndicationCb;

    bt_callback->btmg_gatt_server_cb.gatts_connection_event_cb  = BtConnectionCb;
    bt_callback->btmg_gatt_server_cb.gatts_add_svc_cb           = BtAddSvcMsgCb;
    bt_callback->btmg_gatt_server_cb.gatts_add_char_cb          = BtAddCharMsgCb;
    bt_callback->btmg_gatt_server_cb.gatts_add_desc_cb          = BtAddDescMsgCb;
    bt_callback->btmg_gatt_server_cb.gatts_char_read_req_cb     = BtReadMsgCb;
    bt_callback->btmg_gatt_server_cb.gatts_char_write_req_cb    = BtWriteRequestCb;
    bt_callback->btmg_gatt_server_cb.gatts_desc_read_req_cb     = BtDescReadReqCb;
    bt_callback->btmg_gatt_server_cb.gatts_desc_write_req_cb    = BtDescWriteReqCb;
    bt_callback->btmg_gatt_server_cb.gatts_send_indication_cb   = BtSendIndicationCb;

    bt_manager_init(bt_callback);   // 蓝牙初始化

    btmg_dev_list_new();

    // system(BLE_START_CMD);

    bt_manager_gatt_server_init();
    RegisterBtServer();
    SetAdvParam();
    bt_manager_le_set_random_address();

    Json::Value machine_info;
    if (JsoncppParseRead().ReadFileToJson(MACHINE_INFO_PATH, machine_info) == false) {
        LOGE("Read json from file %s failed", MACHINE_INFO_PATH);
        return;
    }
    std::string sn;
    if (machine_info.isMember("sn") && machine_info["sn"].isString()) {
        sn = machine_info["sn"].asString();
        LOGI("Serial Number [sn]: %s\n", sn.c_str());
    }
    if (ble_name_chr == nullptr) {
        snprintf(ble_name_, sizeof(ble_name_), "MOWER_%s", sn.c_str() + 12);
    } else {
        snprintf(ble_name_, sizeof(ble_name_), ble_name_chr);
    }
    if (ble_broadcast == nullptr) {
        snprintf(broadcast_info_, sizeof(broadcast_info_), "%s_%d", sn.c_str(), BLE_PROTOCOL_VERSION);
    } else {
        snprintf(broadcast_info_, sizeof(broadcast_info_), ble_broadcast);
    }
    LOGI("ble_name_:%s, broadcast_info_:%s", ble_name_, broadcast_info_);
}

void GattServer::RegisterBtConnectionCallback(BTConnectionCallBack callback) {
    bt_connection_callback_ = callback;
}

void GattServer::RegisterBTAddSvcMsgCallback(BTAddSvcMsgCallback callback) {
    bt_gatts_add_service_callback_ = callback;
}

void GattServer::RegisterBTAddCharMsgCallback(BTAddCharMsgCallback callback) {
    bt_gatts_add_char_callback_ = callback;
}

void GattServer::RegisterBTAddDescMsgCallback(BTAddDescMsgCallback callback) {
    bt_gatts_add_desc_callback_ = callback;
}

void GattServer::RegisterBTReadMsgCallback(BTReadMsgCallback callback) {
    bt_gatts_char_read_req_callback_ = callback;
}

void GattServer::RegisterBTWriteMsgCallback(BTWriteMsgCallback callback) {
    bt_gatts_char_write_req_callback_ = callback;
}

void GattServer::RegisterBTDescReadReqCallback(BTDescReadReqCallback callback) {
    bt_gatts_desc_read_req_callback_ = callback;
}

void GattServer::RegisterBTDescWriteReqCallback(BTDescWriteReqCallback callback) {
    bt_gatts_desc_write_req_callback_ = callback;
}

void GattServer::RegisterBTSendIndicationCallback(BTSendIndicationCallback callback) {
    bt_gatts_send_indication_callback_ = callback;
}

//TODO: 调用该接口会崩溃
void GattServer::Stop() {
    bt_manager_gatt_server_deinit();
    system(BLE_STOP_CMD);
    bt_manager_deinit(bt_callback);
    btmg_log_stop();
}

bool GattServer::BroadCast() {
    LOGW("ble_name_:%s,broadcast_info_:%s", ble_name_, broadcast_info_);
    int ret = 0;

    ret = SetAdvData(ble_name_, 0xfff1);
    if (ret != 0) {
        LOGW("SetAdvData ret:%d", ret);
        return false;
    }

    ret = SetScanRsp(broadcast_info_, 0xff);
    if (ret != 0) {
        LOGW("SetScanRsp ret:%d", ret);
        return false;
    }

    ret = bt_manager_le_enable_adv(true);
    if (ret != 0) {
        LOGW("bt_manager_le_enable_adv ret:%d", ret);
        return false;
    }

    LOGI("Broadcast btmg success");
    return true;
}

void GattServer::BtConnectionCb(char *addr, gatts_connection_event_t event, int err) {
    GattServer::GetInstance()->bt_connection_callback_(addr, event, err);
}

void GattServer::BtAddSvcMsgCb(gatts_add_svc_msg_t *p_data) {
    GattServer::GetInstance()->bt_gatts_add_service_callback_(p_data);
}

void GattServer::BtAddCharMsgCb(gatts_add_char_msg_t *p_data) {
    GattServer::GetInstance()->bt_gatts_add_char_callback_(p_data);
}

void GattServer::BtAddDescMsgCb(gatts_add_desc_msg_t *p_data) {
    GattServer::GetInstance()->bt_gatts_add_desc_callback_(p_data);
}

void GattServer::BtReadMsgCb(gatts_char_read_req_t *char_read) {
    GattServer::GetInstance()->bt_gatts_char_read_req_callback_(char_read);
}

void GattServer::BtWriteRequestCb(gatts_char_write_req_t *char_write) {
    if (char_write == nullptr) {
        BTMG_WARNG("ble recv NULL data");
        return;
    }

    // {
    //     BTMG_INFO("char_write_cb trans_id:%d,attr_handle:0x%04x,value_len:%d", char_write->trans_id,char_write->attr_handle,char_write->value_len);
    //     bt_manager_hex_dump((char *)" ", 20, (unsigned char *)char_write->value, char_write->value_len);
    // }

    GattServer::GetInstance()->bt_gatts_char_write_req_callback_(char_write);

    if (char_write->need_rsp) {
        GattServer::GetInstance()->SendWriteResponse(char_write);
    }
}

void GattServer::BtDescReadReqCb(gatts_desc_read_req_t *desc_read) {
    GattServer::GetInstance()->bt_gatts_desc_read_req_callback_(desc_read);
}

void GattServer::BtDescWriteReqCb(gatts_desc_write_req_t *desc_write) {
    GattServer::GetInstance()->bt_gatts_desc_write_req_callback_(desc_write);
}

void GattServer::BtSendIndicationCb(gatts_send_indication_t *send_ind) {
    GattServer::GetInstance()->bt_gatts_send_indication_callback_(send_ind);
}

void GattServer::RegisterBtServer() {
    gatts_add_svc_t     svc;
    gatts_add_char_t    chr1;
    gatts_add_char_t    chr2;
    gatts_add_desc_t    desc1;
    gatts_add_desc_t    desc2;

    BTMG_INFO("add gtt_service uuid:%s\n", DEFAULT_SERVICE_UUID);
    svc.number          = 10;
    svc.uuid            = DEFAULT_SERVICE_UUID;
    svc.primary         = true;
    bt_manager_gatt_server_create_service(&svc);

    chr1.permissions    = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    chr1.properties     = BT_GATT_CHAR_PROPERTY_WRITE;
    chr1.svc_handle     = service_handle;
    chr1.uuid           = DEFAULT_CHAR_UUID1;
    bt_manager_gatt_server_add_characteristic(&chr1);

    desc1.permissions   = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    desc1.uuid          = CCCD_UUID;
    desc1.svc_handle    = service_handle;
    bt_manager_gatt_server_add_descriptor(&desc1);

    chr2.permissions    = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    chr2.properties     = BT_GATT_CHAR_PROPERTY_READ | BT_GATT_CHAR_PROPERTY_WRITE | BT_GATT_CHAR_PROPERTY_NOTIFY;
    chr2.svc_handle     = service_handle;
    chr2.uuid           = DEFAULT_CHAR_UUID2;
    bt_manager_gatt_server_add_characteristic(&chr2);

    desc2.permissions   = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    desc2.uuid          = CCCD_UUID;
    desc2.svc_handle    = service_handle;
    bt_manager_gatt_server_add_descriptor(&desc2);
}

void GattServer::SetAdvParam(void) {
    btmg_le_advertising_parameters_t adv_params;

    adv_params.min_interval     = 0x0020;
    adv_params.max_interval     = 0x01E0; /*range from 0x0020 to 0x4000*/
    adv_params.own_addr_type    = BTMG_LE_RANDOM_ADDRESS;
    adv_params.adv_type         = BTMG_LE_ADV_IND; /*ADV_IND*/
    adv_params.chan_map         = BTMG_LE_ADV_CHANNEL_ALL; /*0x07, *bit0:channel 37, bit1: channel 38, bit2: channel39*/
    adv_params.filter           = BTMG_LE_PROCESS_ALL_REQ;
    bt_manager_le_set_adv_param(&adv_params);
}

int GattServer::SetAdvData(const char *ble_name_, uint16_t uuid) {
    int index = 0;
    char advdata[31] = {0};

    advdata[index]      = 0x02;     // flag len
    advdata[index + 1]  = 0x01;     // type for flag
    advdata[index + 2]  = 0x1A;     // 0x05

    index += advdata[index] + 1;

    advdata[index]      = strlen(ble_name_) + 1; // name len
    advdata[index + 1]  = 0x09;                 // type for local name
    strcpy(&(advdata[index + 2]), ble_name_);
    index += advdata[index] + 1;

    advdata[index]      = 0x03;     // uuid len
    advdata[index + 1]  = 0x03;     // type for complete list of 16-bit uuid
    advdata[index + 2]  = (char)(uuid & 0xFF);
    advdata[index + 3]  = (char)((uuid >> 8) & 0xFF);
    index += advdata[index] + 1;
    btmg_adv_data_t adv;
    adv.data_len = index;
    memcpy(adv.data, advdata, 31);
    return bt_manager_le_set_adv_data(&adv);
}

int GattServer::SetScanRsp(const char *rspdata, const uint8_t type) {
    int index = 0;
    char rsp_data[31] = {0};
    rsp_data[index] = strlen(rspdata) + sizeof(uint8_t);
    rsp_data[index + 1] = type;
    strcpy(&(rsp_data[index + 2]), rspdata);
    index += rsp_data[index] + sizeof(uint8_t);

    btmg_scan_rsp_data_t adv;
    adv.data_len = index;
    memcpy(adv.data, rsp_data, 31);

    printf("index:%d\n", index);
    for (int i = 0; i < 31; i++) {
        printf("%d ", rsp_data[i]);
    }
    printf("\n");

    return bt_manager_le_set_scan_rsp_data(&adv);
}

int GattServer::BtSendIndication(int attr_handle, char *data, int len) {
    if (data == nullptr || len == 0) {
        return -1;
    }

    gatts_indication_data_t     indication_data;
    indication_data.attr_handle = attr_handle;
    indication_data.value       = data;
    indication_data.value_len   = len;

    return bt_manager_gatt_server_send_indication(&indication_data);
}

int GattServer::BtSendNotify(int attr_handle, char *data, int len) {
    if (data == nullptr || len == 0) {
        return -1;
    }

    gatts_notify_data_t     notify_data;
    notify_data.attr_handle = attr_handle;
    notify_data.value       = data;
    notify_data.value_len   = len;
    return bt_manager_gatt_server_send_notify(&notify_data);
}

void GattServer::SendWriteResponse(gatts_char_write_req_t *char_write) {
    gatts_write_rsp_t   data;
    data.trans_id       = char_write->trans_id;
    data.attr_handle    = char_write->attr_handle;
    data.state          = BT_GATT_SUCCESS;
    if (bt_manager_gatt_server_send_write_response(&data) != 0) {
        LOGE("send write response failed!\n");
    }
}

void GattServer::DefaultBtConnectionCb(char *addr, gatts_connection_event_t event, int err) {
    if (event == BT_GATT_CONNECTION) {
        BTMG_INFO("gatt server Connected: %s\n", addr);
    } else if (event == BT_GATT_DISCONNECT) {
        BTMG_INFO("gatt server Disconnected: %s\n", addr);
    } else {
        BTMG_INFO("gatt server event unkown.\n");
    }
}

void GattServer::DefaultBtAddSvcMsgCb(gatts_add_svc_msg_t *p_data) {
    if (p_data != nullptr) {
        service_handle = p_data->svc_handle;
        BTMG_INFO("add service handle: %d, handle max number: %d\n", service_handle, p_data->handle_num);
    }
}

void GattServer::DefaultBtAddCharMsgCb(gatts_add_char_msg_t *p_data) {
    static int char_handle = 0;
    static int notify_handle = 0;
    static int indicate_handle = 0;
    if (p_data != nullptr) {
        BTMG_INFO("add char,uuid: %s,chr handle is 0x%04x\n", p_data->uuid, p_data->char_handle);
        if (strcmp(p_data->uuid, DEFAULT_CHAR_UUID2) == 0) {
            notify_handle = p_data->char_handle;
            BTMG_INFO("notify_handle:%d", notify_handle);
        } else if (strcmp(p_data->uuid, DEFAULT_CHAR_UUID1) == 0) {
            indicate_handle = p_data->char_handle;
            BTMG_INFO("indicate_handle:%d", indicate_handle);
        } else {
            char_handle = p_data->char_handle;
            BTMG_INFO("char_handle:%d", char_handle);
        }
    }
}

void GattServer::DefaultBtAddDescMsgCb(gatts_add_desc_msg_t *p_data) {
    if (p_data != nullptr) {
        BTMG_INFO("desc handle is 0x%04x\n", p_data->desc_handle);
    }
}

void GattServer::DefaultBtReadMsgCb(gatts_char_read_req_t *char_read) {
    char value[1];
    static unsigned char count = 0;

    if(char_read == nullptr) {
        BTMG_INFO("input null point !!!");
        return;
    }
    BTMG_INFO("trans_id:%d,attr_handle:0x%04x,offset:%d\n", char_read->trans_id, char_read->attr_handle, char_read->offset);

    if (char_read) {
        gatts_send_read_rsp_t data;
        data.trans_id       = char_read->trans_id;
        data.attr_handle    = char_read->attr_handle;
        data.status         = 0x0b;
        data.auth_req       = 0x00;
        value[0]            = count;
        data.value          = value;
        data.value_len      = 1;
        bt_manager_gatt_server_send_read_response(&data);
        count++;
    }
}

void GattServer::DefaultBtWriteRequestCb(gatts_char_write_req_t *char_write) {
    if (char_write == nullptr) {
        BTMG_INFO("ble recv NULL data");
        return;
    }

    {
        BTMG_INFO("char_write_cb trans_id:%d,attr_handle:0x%04x,value_len:%d", char_write->trans_id,char_write->attr_handle,char_write->value_len);
        bt_manager_hex_dump((char *)" ", 20, (unsigned char *)char_write->value, char_write->value_len);
    }

    if (char_write->need_rsp) {
        GattServer::GetInstance()->SendWriteResponse(char_write);
    }
}

void GattServer::DefaultBtDescReadReqCb(gatts_desc_read_req_t *desc_read) {
    if(desc_read == nullptr) {
        BTMG_INFO("input null point !!!");
        return;
    }

    char value[1];
    static unsigned char count = 0;
    BTMG_INFO("trans_id:%d,attr_handle:0x%04x,offset:%d\n", desc_read->trans_id, desc_read->attr_handle, desc_read->offset);

    if (desc_read) {
        gatts_send_read_rsp_t data;
        data.trans_id       = desc_read->trans_id;
        data.attr_handle    = desc_read->attr_handle;
        data.status         = 0x0b;
        data.auth_req       = 0x00;
        value[0]            = count;
        data.value          = value;
        data.value_len      = 1;
        bt_manager_gatt_server_send_read_response(&data);
        count++;
    }
}
 
void GattServer::DefaultBtDescWriteReqCb(gatts_desc_write_req_t *desc_write) {
    // BTMG_INFO("char_write_cb trans_id:%d,attr_handle:0x%04x,value_len:%d", desc_write->trans_id,desc_write->attr_handle,desc_write->value_len);

    if (desc_write->need_rsp) {
        gatts_write_rsp_t data;
        data.trans_id       = desc_write->trans_id;
        data.attr_handle    = desc_write->attr_handle;
        data.state          = BT_GATT_SUCCESS;
        if (bt_manager_gatt_server_send_write_response(&data) == 0) {
            BTMG_INFO("send write response success!\n");
        } else {
            BTMG_WARNG("send write response failed!\n");
        }
    }
}

void GattServer::DefaultBtSendIndicationCb(gatts_send_indication_t *send_ind) {
    BTMG_INFO("enter_func %d\n", __LINE__);
}

int GattServer::BtDisconnect(void) {
    return bt_manager_le_disconnect();
}
