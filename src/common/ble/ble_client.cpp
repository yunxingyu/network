#include "ble_client.h"
#include "file_utils.h"
#include "ld_log.h"
#include "bt_dev_list.h"
#include "bt_log.h"
#include "date_time.h"
#include "aes128.h"
#include <cstdio>

BleClient::BleClient() : ModelBle() {
    ble_process_map_.insert(std::make_pair(BleStatus::BS_UNCONNECT,     std::bind(&BleClient::BsUnconnect, this)));
    ble_process_map_.insert(std::make_pair(BleStatus::BS_PIN_CHECKING,  std::bind(&BleClient::BsPinChecking, this)));
    ble_process_map_.insert(std::make_pair(BleStatus::BS_CONNECTED,     std::bind(&BleClient::BsConnected, this)));
}

BleClient::~BleClient() {
    Stop();
}

void BleClient::OnInit() {
    BLE_SERVICE->Init();
    BLE_SERVICE->RegisterBtConnectionCallback([this](char *addr, gatts_connection_event_t event, int err) {
        GatConnectCb(addr, event, err);
    });
    BLE_SERVICE->RegisterBTWriteMsgCallback([this](gatts_char_write_req_t *char_write) {
        GatMessageCb(char_write);
    });

    ble_task_ptr_ = std::make_shared<BleTask>();
    ble_task_ptr_->RegisterSendDataCallback([this](uint8_t package_type, uint8_t package_cmd, char *p_data, int p_data_len) {
        return SendData(package_type, package_cmd, p_data, p_data_len);
    });
    ble_task_ptr_->RegisterUpdateHeartTimeCallback([this](uint64_t heartbeat_time_ms) {
        UpdateHeartTimems(heartbeat_time_ms);
    });

    LOGD("BleClient::OnInit success");
}

void BleClient::Start() {
    if (thread_flag_ == false) {
        thread_flag_ = true;
        ble_thread_ = std::thread(std::bind(&BleClient::WorkThread, this));
    }
}

void BleClient::Stop() {
    if (thread_flag_ == true) {
        thread_flag_ = false;
        if (ble_thread_.joinable()) {
            ble_thread_.join();
        }
    }

    BLE_SERVICE->Stop();
}

void BleClient::PubData(uint8_t cmd, const char* data, uint32_t len)
{
    SendData((uint8_t)0x01, cmd, data, len);
}

void BleClient::WorkThread(void) {
    LOGD("BleClient::WorkThread success");

    uint64_t start_time_ms = 0;
    uint64_t sleep_time_ms = 0;

    while (thread_flag_) {
        start_time_ms = GetCurrentTickMs();
        std::map<BleStatus, BleStatusProcssFunction>::iterator itor = ble_process_map_.find(ble_status_);
        if (itor != ble_process_map_.end()) {
            ble_new_status_ = itor->second();
        }
        if (ble_status_ != ble_new_status_) {
            LOGD("Ble status has changed, current_status:%d, new_status:%d", ble_status_, ble_new_status_);
            ble_status_ = ble_new_status_;
            ble_status_changed_ = true;
        }

        sleep_time_ms = loop_interval_ - (GetCurrentTickMs() - start_time_ms);
        if (sleep_time_ms > 0) {
            SleepMs(sleep_time_ms);
        } else {
            LOGD("Work loop too long time! mow_status_:%d, takes:%dms", ble_status_, (loop_interval_ - sleep_time_ms));
        }
    }
}

void BleClient::UpdateConnected(bool connect_flag) {
    connect_flag_ = connect_flag;
}

bool BleClient::IsConnected(void) {
    return connect_flag_;
}

BleStatus BleClient::BsUnconnect() {
    static bool broadcast_success = false;
    if (ble_status_changed_ == true) {
        broadcast_success = false;
        ble_status_changed_ = false;
    }

    if (broadcast_success == false) {
        LOGD("need broadcast");
        if ((broadcast_success = BLE_SERVICE->BroadCast()) == true) {
            LOGD("Broadcast btmg success");
        }
    }

    if (connect_flag_ == true) {
        return BleStatus::BS_PIN_CHECKING;
    }

    return BleStatus::BS_UNCONNECT;
}

BleStatus BleClient::BsPinChecking() {
    if (ble_status_changed_ == true) {
        ble_status_changed_ = false;
        pin_check_flag_     = false;
    }

    if (connect_flag_ == false) {
        return BleStatus::BS_UNCONNECT;
    }

    if (pin_check_flag_ == true) {
        return BleStatus::BS_CONNECTED;
    }

    return BleStatus::BS_PIN_CHECKING;
}

BleStatus BleClient::BsConnected() {
    if (ble_status_changed_ == true) {
        ble_status_changed_ = false;
    }

    if (connect_flag_ == false) {
        return BleStatus::BS_UNCONNECT;
    }

    return BleStatus::BS_CONNECTED;
}

void BleClient::GatConnectCb(char *addr, gatts_connection_event_t event, int err) {
    if (event == BT_GATT_CONNECTION) {
        UpdateConnected(true);
        LOGD("gatt server Connected: %s", addr);

    } else if (event == BT_GATT_DISCONNECT) {
        UpdateConnected(false);
        LOGD("gatt server Disconnected: %s", addr);

    } else {
        LOGD("gatt server event unkown.");
    }
}

void BleClient::GatMessageCb(gatts_char_write_req_t *char_write) {
    if (char_write != nullptr && char_write->value_len > 0) {
        RecvData(char_write->value, char_write->value_len);
    }
}

void BleClient::UpdateHeartTimems(uint64_t heartbeat_time_ms) {
    last_heart_ms_ = heartbeat_time_ms;
}

int32_t BleClient::SendData(uint8_t package_type, uint8_t package_cmd, const char *p_data, uint32_t p_data_len) {

    // 数据加密 + 封装协议
    if (p_data == nullptr || p_data_len <= 0) {
        return -1;
    }

    LOGD("package_type:%d,package_cmd:%d,p_data_len:%d", package_type, package_cmd, p_data_len);
    std::vector<LDBleSendPackage> data_vec;
    if(!LDParseData::pack_total_data(p_data, p_data_len, uint8_t(0x01), data_vec)){
        std::cout << "pack total data failed" << std::endl;
    }

    for(auto itor : data_vec){
        int ret = BLE_SERVICE->BtSendNotify(0x0010, itor.data, itor.data_len);
        if (ret != 0) {
            LOGE("ERROR! cur_package_len:%d, error_ret:%d", itor.data_len, ret);
            return -1;
        }
    }

    return 0;
}

void BleClient::RecvData(char* p_data, int p_data_len) {

    LDBleSubPackage sub_package;
    std::string err_msg;
    if(!LDParseData::parse_ble_data((uint8_t *)p_data, p_data_len, sub_package, err_msg)){
        LOGE("parse_ble_data err:%s", err_msg.c_str());
        return;
    }

    if(LDParseData::IsAckPack(sub_package)){
        LOGD("recv ack package is ack, ack_package_cmd:%02x", sub_package.pack_header.pack_cmd);
        return;
    }

    LDBleTotalPackage recv_total_package;
    auto itor = recv_pack_map_.find(sub_package.pack_header.pack_cmd);
    if(itor != recv_pack_map_.end()){
        recv_total_package = itor->second;
    }

    if(!LDParseData::is_finish_recv_allData(recv_total_package, sub_package)){
        recv_pack_map_[sub_package.pack_header.pack_cmd] = recv_total_package;
        LOGD("not finish recv all data, pack_cmd:%02x", sub_package.pack_header.pack_cmd);
        return;
    }

    // 提取数据
    int max_len = recv_total_package.pack_total * MAX_PACK_DATA_LEN;
    std::vector<char> recv_data;
    recv_data.resize(max_len);

    int buff_len = 0;
    for(auto pack_itor : recv_total_package.data_map){
        int cur_len = pack_itor.second.data_len;
        buff_len += cur_len;

        memcpy((void *)(recv_data.data() + buff_len), pack_itor.second.data, cur_len);
    }

    ble_task_ptr_->RecvMessageProcessor(recv_total_package.pack_type, recv_total_package.pack_cmd, (uint8_t *)recv_data.data(), buff_len);
    return;
}