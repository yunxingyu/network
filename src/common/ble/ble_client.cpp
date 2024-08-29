#include "ble_client.h"
#include "file_utils.h"
#include "ld_log.h"
#include "bt_dev_list.h"
#include "bt_log.h"
#include "date_time.h"
#include "aes128.h"

// --------------------------------------------------------------
//                          CRC16校验
// --------------------------------------------------------------
static const uint8_t chCRCHTalbe[] = // CRC 校验数组
    {0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
     0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1,
     0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1,
     0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40};

static const uint8_t chCRCLTalbe[] = // CRC 校验数组
    {0x00, 0xC0, 0xC1, 0x01, 0xC3, 0x03, 0x02, 0xC2, 0xC6, 0x06, 0x07, 0xC7, 0x05, 0xC5, 0xC4, 0x04, 0xCC, 0x0C,
     0x0D, 0xCD, 0x0F, 0xCF, 0xCE, 0x0E, 0x0A, 0xCA, 0xCB, 0x0B, 0xC9, 0x09, 0x08, 0xC8, 0xD8, 0x18, 0x19, 0xD9,
     0x1B, 0xDB, 0xDA, 0x1A, 0x1E, 0xDE, 0xDF, 0x1F, 0xDD, 0x1D, 0x1C, 0xDC, 0x14, 0xD4, 0xD5, 0x15, 0xD7, 0x17,
     0x16, 0xD6, 0xD2, 0x12, 0x13, 0xD3, 0x11, 0xD1, 0xD0, 0x10, 0xF0, 0x30, 0x31, 0xF1, 0x33, 0xF3, 0xF2, 0x32,
     0x36, 0xF6, 0xF7, 0x37, 0xF5, 0x35, 0x34, 0xF4, 0x3C, 0xFC, 0xFD, 0x3D, 0xFF, 0x3F, 0x3E, 0xFE, 0xFA, 0x3A,
     0x3B, 0xFB, 0x39, 0xF9, 0xF8, 0x38, 0x28, 0xE8, 0xE9, 0x29, 0xEB, 0x2B, 0x2A, 0xEA, 0xEE, 0x2E, 0x2F, 0xEF,
     0x2D, 0xED, 0xEC, 0x2C, 0xE4, 0x24, 0x25, 0xE5, 0x27, 0xE7, 0xE6, 0x26, 0x22, 0xE2, 0xE3, 0x23, 0xE1, 0x21,
     0x20, 0xE0, 0xA0, 0x60, 0x61, 0xA1, 0x63, 0xA3, 0xA2, 0x62, 0x66, 0xA6, 0xA7, 0x67, 0xA5, 0x65, 0x64, 0xA4,
     0x6C, 0xAC, 0xAD, 0x6D, 0xAF, 0x6F, 0x6E, 0xAE, 0xAA, 0x6A, 0x6B, 0xAB, 0x69, 0xA9, 0xA8, 0x68, 0x78, 0xB8,
     0xB9, 0x79, 0xBB, 0x7B, 0x7A, 0xBA, 0xBE, 0x7E, 0x7F, 0xBF, 0x7D, 0xBD, 0xBC, 0x7C, 0xB4, 0x74, 0x75, 0xB5,
     0x77, 0xB7, 0xB6, 0x76, 0x72, 0xB2, 0xB3, 0x73, 0xB1, 0x71, 0x70, 0xB0, 0x50, 0x90, 0x91, 0x51, 0x93, 0x53,
     0x52, 0x92, 0x96, 0x56, 0x57, 0x97, 0x55, 0x95, 0x94, 0x54, 0x9C, 0x5C, 0x5D, 0x9D, 0x5F, 0x9F, 0x9E, 0x5E,
     0x5A, 0x9A, 0x9B, 0x5B, 0x99, 0x59, 0x58, 0x98, 0x88, 0x48, 0x49, 0x89, 0x4B, 0x8B, 0x8A, 0x4A, 0x4E, 0x8E,
     0x8F, 0x4F, 0x8D, 0x4D, 0x4C, 0x8C, 0x44, 0x84, 0x85, 0x45, 0x87, 0x47, 0x46, 0x86, 0x82, 0x42, 0x43, 0x83,
     0x41, 0x81, 0x80, 0x40};

static uint16_t CRC16_Cal(uint16_t inital, const uint8_t *pchMsg, int32_t offset, uint16_t wDataLen) {
    uint8_t chCRCHi = (inital >> 8);
    uint8_t chCRCLo = (inital & 0xff);
    uint16_t wIndex;
    pchMsg += offset;
    while (wDataLen--) {
        wIndex  = chCRCLo ^ *pchMsg++;
        chCRCLo = chCRCHi ^ chCRCHTalbe[wIndex];
        chCRCHi = chCRCLTalbe[wIndex];
    }
    return ((chCRCHi << 8) | chCRCLo);
}

BleClient::BleClient() : ModelBle() {
    ble_process_map_.insert(std::make_pair(BleStatus::BS_UNCONNECT,     std::bind(&BleClient::BsUnconnect, this)));
    ble_process_map_.insert(std::make_pair(BleStatus::BS_PIN_CHECKING,  std::bind(&BleClient::BsPinChecking, this)));
    ble_process_map_.insert(std::make_pair(BleStatus::BS_CONNECTED,     std::bind(&BleClient::BsConnected, this)));
    send_buf_ = new char[SEND_BUF_LEN];
    recv_buf_ = new char[RECV_BUF_LEN];
    send_buf_[0] = BLE_PACKAGE_PROTOCOL_HEAD1;
    send_buf_[1] = BLE_PACKAGE_PROTOCOL_HEAD2;
}

BleClient::~BleClient() {
    Stop();

    if (send_buf_) {
        delete[] send_buf_;
        send_buf_ = nullptr;
    }
    if (recv_buf_) {
        delete[] recv_buf_;
        recv_buf_ = nullptr;
    }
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
        // // TODO：测试代码后续删
        // std::string send_str = "Hello world";
        // SendData(PACKAGE_TYPE_CMD_CTL, LD_BLE_CMD_PIN_VERIFICATION, (char *)send_str.c_str(), send_str.size());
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
    HEXDUMP(p_data, p_data_len);
    
    uint16_t need_send_len = p_data_len;
    uint8_t total_packages = (need_send_len <= MAX_PACKAGE_DATA_LEN) ? 1 : 
                             ((need_send_len % MAX_PACKAGE_DATA_LEN == 0) ? (need_send_len / MAX_PACKAGE_DATA_LEN) : 
                             ((int)(need_send_len / MAX_PACKAGE_DATA_LEN) + 1));
    uint8_t cur_package_num = 0;
    uint16_t total_send_len = 0;
    uint32_t aes_key[AES_KEY_SIZE] = {AES_KEY};
    uint32_t exp_Key[AES_EXPKEY_SIZE] = {0};
    AES_keyschedule_enc(aes_key, exp_Key);

    while(need_send_len > 0) {
        send_buf_[2] = package_type;
        send_buf_[3] = package_cmd;
        send_buf_[4] = total_packages;
        send_buf_[5] = ++cur_package_num;
        uint8_t cur_data_len = (need_send_len >= MAX_PACKAGE_DATA_LEN) ? MAX_PACKAGE_DATA_LEN : need_send_len;
        uint8_t cur_package_len = 0;
        memcpy((void *)(send_buf_+ HEAD_DATA_LEN), (void *)(p_data + p_data_len - need_send_len), cur_data_len);
        cur_package_len += cur_data_len;

        if (cur_data_len % AES_MIN_DATA_LEN != 0) {
            uint8_t zero_len = AES_MIN_DATA_LEN - (cur_data_len % AES_MIN_DATA_LEN);
            memset((void *)(send_buf_ + HEAD_DATA_LEN + cur_data_len), 0, zero_len);
            cur_package_len += zero_len;
        }
        send_buf_[6] = cur_package_len;
        send_buf_[7] = cur_data_len;

        HEXDUMP(send_buf_ + 2, HEAD_DATA_LEN + cur_package_len - 2);
        uint16_t crc = CRC16_Cal(0xFFFF, (uint8_t *)send_buf_, 2, HEAD_DATA_LEN + cur_package_len - 2);
        memcpy((void *)(send_buf_ + HEAD_DATA_LEN + cur_package_len), &crc, CRC_DATA_LEN);
        LOGD("cur_package_len:%d, cur_data_len:%d, crc:%d", cur_package_len, cur_data_len, crc);

        char aes_out_data[SEND_BUF_LEN] = {0};
        char *aes_in  = send_buf_ + HEAD_DATA_LEN;
        char *aes_out = aes_out_data;
        for (int i = 0; i < cur_package_len; i += AES_MIN_DATA_LEN) {
            AES_encrypt((uint32_t *)aes_in, (uint32_t *)aes_out, exp_Key);
            aes_in  += AES_MIN_DATA_LEN;
            aes_out += AES_MIN_DATA_LEN;
        }
        memcpy((void *)(send_buf_ + HEAD_DATA_LEN), aes_out_data, cur_package_len);

        cur_package_len += HEAD_DATA_LEN;
        cur_package_len += CRC_DATA_LEN;

        int ret = BLE_SERVICE->BtSendNotify(0x0010, send_buf_, cur_package_len);
        if (ret != 0) {
            LOGE("ERROR! cur_package_len:%d, error_ret:%d", cur_package_len, ret);
            need_send_len = 0;
            return -1;
        }

        HEXDUMP(send_buf_, cur_package_len);
        LOGI("send_btdata:package_type:%d,package_cmd:%d,total_packages:%d,cur_package_num:%d,data_len:%d", package_type,package_cmd,total_packages,cur_package_num,send_buf_[6]);
        LOGI("p_data_len:%d,total_packages:%d,cur_package_num:%d,cur_package_len:%d", p_data_len, total_packages,cur_package_num,cur_package_len);
        need_send_len -= cur_data_len;
        total_send_len += cur_package_len;
    }

    return total_send_len;
}

void BleClient::RecvData(char* p_data, int p_data_len) {
    // 协议解析 + 数据解密
    if (p_data == nullptr || p_data_len < HEAD_DATA_LEN + CRC_DATA_LEN) {
        LOGE("Invalid data, p_data_len:%d", p_data_len);
        return; // 不满足最小包长
    }

    if (p_data[0] != BLE_PACKAGE_PROTOCOL_HEAD1 || p_data[1] != BLE_PACKAGE_PROTOCOL_HEAD2) {
        LOGE("Invalid protocol head %d %d", p_data[0], p_data[1]);
        return;
    }

    uint8_t package_type    = p_data[2];
    uint8_t byte_cmd        = p_data[3];
    uint8_t total_packages  = p_data[4];
    uint8_t cur_package     = p_data[5];
    uint8_t data_len        = p_data[6];
    uint8_t valid_data_len  = p_data[7];

    LOGD("recv data p_data_len:%d,data_len:%d,valid_data_len:%d", p_data_len, data_len, valid_data_len);
    if (cur_recv_index_ + data_len > RECV_BUF_LEN) {
        LOGE("Data len longer than recv buf len, total_len:%d, recv_buf_len", cur_recv_index_ + data_len, RECV_BUF_LEN);
        return;
    }

    uint32_t aes_key[AES_KEY_SIZE]    = {AES_KEY};
    uint32_t exp_Key[AES_EXPKEY_SIZE] = {0};
    AES_keyschedule_dec(aes_key, exp_Key);

    char aes_out_data[SEND_BUF_LEN] = {0};
    char *aes_in  = p_data + HEAD_DATA_LEN;
    char *aes_out = aes_out_data;
    memcpy(aes_out, p_data + 2, HEAD_DATA_LEN - 2);
    aes_out = aes_out + HEAD_DATA_LEN - 2;
    for (int i = 0; i < data_len; i += AES_MIN_DATA_LEN) {
        AES_decrypt((uint32_t *)aes_in, (uint32_t *)aes_out, exp_Key);
        aes_in  += AES_MIN_DATA_LEN;
        aes_out += AES_MIN_DATA_LEN;
    }

    HEXDUMP(aes_out_data, HEAD_DATA_LEN + data_len - 2);

    // CRC校验
    uint16_t crc         = CRC16_Cal(0xFFFF, (uint8_t *)aes_out_data, 0, HEAD_DATA_LEN - 2 + data_len);
    uint16_t package_crc = *(uint16_t *)(p_data + HEAD_DATA_LEN + data_len);
    LOGD("crc:%d, package_crc:%d", crc, package_crc);

    if (crc != package_crc) {
        LOGE("crc error");
        return;
    }

    LOGI("recv_btdata:package_type:%d,package_cmd:%d,total_packages:%d,cur_package_num:%d,data_len:%d", p_data[2],p_data[3],p_data[4],p_data[5],send_buf_[6]);

    memcpy((void *)(recv_buf_ + cur_recv_index_), aes_out_data + HEAD_DATA_LEN - 2, valid_data_len);
    cur_recv_index_ += valid_data_len;

    if (total_packages == cur_package) {
        ble_task_ptr_->RecvMessageProcessor(package_type, byte_cmd, (uint8_t *)recv_buf_, cur_recv_index_);
        cur_recv_index_ = 0;
        return;
    }
}