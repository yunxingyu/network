#include "gatt_service.h"
#include "bt_dev_list.h"
#include "bt_log.h"
#include "stdlib.h"
#include "stdio.h"

#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "file_utils.h"
#include "ld_log.h"

GattServer *GattServer::instance_ = nullptr;

GattServer *GattServer::GetInstance() {
    if (instance_ == nullptr) {
        instance_ = new GattServer();
    }
    return instance_;
}

GattServer::GattServer() {}

GattServer::~GattServer() {}

void GattServer::Init(char *ble_name_chr, char *ble_broadcast) {
    if (FileUtils::CreateEmptyFile(LD_BLE_LOG) == true) {   // 蓝牙日志
        LOGD("Create %s ble_//LOG", LD_BLE_LOG);
        btmg_set_log_file_path((char *)(LD_BLE_LOG));
    }

    bt_manager_preinit(&bt_callback);   // 蓝牙预初使化

    bt_manager_set_default_profile(true);   // 指定使用默认的profile

    // 3.注册回调函数
    bt_callback->btmg_gatt_server_cb.gatts_connection_event_cb  = BtConnectionCb;
    bt_callback->btmg_gatt_server_cb.gatts_char_write_req_cb    = BtWriteRequestCb;


    bt_manager_init(bt_callback);   // 蓝牙初始化

    btmg_dev_list_new();

    system(BLE_START_CMD);

    bt_manager_gatt_server_init();
    RegisterBtServer();
    SetAdvParam();
    bt_manager_le_set_random_address();

    char ble_name[16] = {0};
    char broadcast_info[64] = {0};
    if (ble_name_chr == nullptr && ble_broadcast == nullptr) {
        Json::Value machine_info;
        if (JsoncppParseRead().ReadFileToJson(MACHINE_INFO_PATH, machine_info) == false) {
            LOGE("Read json from file %s failed", MACHINE_INFO_PATH);
            return;
        }
        std::string sn;
        if (machine_info.isMember("sn") && machine_info["sn"].isString()) {
            sn = machine_info["sn"].asString();
            LOGI("Serial Number (SN):%s\n", sn.c_str());
        }

        snprintf(ble_name, sizeof(ble_name), "MOWER_%s", sn.c_str() + 12);
        snprintf(broadcast_info, sizeof(broadcast_info), sn.c_str());
    } else {
        snprintf(ble_name, sizeof(ble_name), ble_name_chr);
        snprintf(broadcast_info, sizeof(broadcast_info), ble_broadcast);
    }

    LOGI("ble_name:%s, broadcast_info:%s", ble_name, broadcast_info);
    SetAdvData(ble_name, 0xfff1);
    SetScanRsp(broadcast_info, 0xff);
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

void GattServer::Stop() {
    bt_manager_gatt_server_deinit();
    system(BLE_STOP_CMD);
    bt_manager_deinit(bt_callback);
    btmg_log_stop();
}

bool GattServer::BroadCast() {
    if (bt_manager_le_enable_adv(true) > 0) {
        LOGE("Broadcast btmg failed");
        return false;
    }
    
    LOGD("Broadcast btmg success");
    return true;
}

void GattServer::BtConnectionCb(char *addr, gatts_connection_event_t event, int err) {
    BLE_SERVICE->bt_connection_callback_(addr, event, err);
}

void GattServer::BtAddSvcMsgCb(gatts_add_svc_msg_t *pData) {
    BLE_SERVICE->bt_gatts_add_service_callback_(pData);
}

void GattServer::BtAddCharMsgCb(gatts_add_char_msg_t *pData) {
    BLE_SERVICE->bt_gatts_add_char_callback_(pData);
}

void GattServer::BtAddDescMsgCb(gatts_add_desc_msg_t *pData) {
    BLE_SERVICE->bt_gatts_add_desc_callback_(pData);
}

void GattServer::BtReadMsgCb(gatts_char_read_req_t *char_read) {
    BLE_SERVICE->bt_gatts_char_read_req_callback_(char_read);
}

void GattServer::BtWriteRequestCb(gatts_char_write_req_t *char_write) {
    if (char_write == nullptr) {
        LOGE("ble recv NULL data");
        return;
    }

    {
        BTMG_INFO("write need rsp: %d", char_write->need_rsp);
        BTMG_INFO("attr_handle: 0x%04x, tran_id: %d, len: %d", char_write->attr_handle, char_write->trans_id, char_write->value_len);
        bt_manager_hex_dump((char *)" ", 20, (unsigned char *)char_write->value, char_write->value_len);
    }

    BLE_SERVICE->bt_gatts_char_write_req_callback_(char_write);

    if (char_write->need_rsp) {
        BLE_SERVICE->SendWriteResponse(char_write);
    }
}

void GattServer::BtDescReadReqCb(gatts_desc_read_req_t *desc_read) {
    BLE_SERVICE->bt_gatts_desc_read_req_callback_(desc_read);
}

void GattServer::BtDescWriteReqCb(gatts_desc_write_req_t *desc_write) {
    BLE_SERVICE->bt_gatts_desc_write_req_callback_(desc_write);
}

void GattServer::BtSendIndicationCb(gatts_send_indication_t *send_ind) {
    BLE_SERVICE->bt_gatts_send_indication_callback_(send_ind);
}

void GattServer::RegisterBtServer() {
    gatts_add_svc_t     svc;
    gatts_add_char_t    chr1;
    gatts_add_char_t    chr2;
    gatts_add_desc_t    desc1;
    gatts_add_desc_t    desc2;

    LOGI("add service,uuid:%s\n", DEFAULT_SERVICE_UUID);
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
    // bt_manager_le_SetAdvParam(&adv_params);
    bt_manager_le_set_adv_param(&adv_params);
}

void GattServer::SetAdvData(const char *ble_name, uint16_t uuid) {
    int index = 0;
    char advdata[31] = {0};

    advdata[index]      = 0x02;     /* flag len */
    advdata[index + 1]  = 0x01; /* type for flag */
    advdata[index + 2]  = 0x1A; // 0x05

    index += advdata[index] + 1;

    advdata[index]      = strlen(ble_name) + 1; /* name len */
    advdata[index + 1]  = 0x09;             /* type for local name */
    strcpy(&(advdata[index + 2]), ble_name);
    index += advdata[index] + 1;

    advdata[index]      = 0x03;     /* uuid len */
    advdata[index + 1]  = 0x03; /* type for complete list of 16-bit uuid */
    advdata[index + 2]  = (char)(uuid & 0xFF);
    advdata[index + 3]  = (char)((uuid >> 8) & 0xFF);
    index += advdata[index] + 1;
    btmg_adv_data_t adv;
    adv.data_len = index;
    memcpy(adv.data, advdata, 31);
    bt_manager_le_set_adv_data(&adv);
}

void GattServer::SetScanRsp(const char *rspdata, const uint8_t type) {
    btmg_scan_rsp_data_t adv;
    char rsp_data[31] = {0};
    rsp_data[0] = strlen(rspdata) + sizeof(uint8_t);
    rsp_data[1] = type;
    strcpy(&(rsp_data[2]), rspdata);
    memcpy(adv.data, rsp_data, 31);
    bt_manager_le_set_scan_rsp_data(&adv);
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
    int ret = bt_manager_gatt_server_send_notify(&notify_data);
    return ret;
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


