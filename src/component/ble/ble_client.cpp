#include "ble_client.h"
#include "file_utils.h"
#include "ld_log.h"
#include "bt_dev_list.h"
#include "bt_log.h"
#include "date_time.h"

BleClient::BleClient(IotEnvironment* ble_env) {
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

void BleClient::WorkThread(void) {
    LOGD("BleClient::WorkThread");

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
        broadcast_success = BLE_SERVICE->BroadCast();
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
        RecvData((uint8_t *)char_write->value, char_write->value_len);
    }
}

int32_t BleClient::SendData(char *p_data, int p_data_len) {
    // 数据加密 + 封装协议
    
    return 0;
}

void BleClient::RecvData(const uint8_t* buf, int len) {
    // 协议解析 + 数据解密
}