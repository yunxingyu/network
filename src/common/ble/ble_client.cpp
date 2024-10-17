#include "ble_client.h"
#include "file_utils.h"
#include "ld_log.h"
#include "bt_dev_list.h"
#include "bt_log.h"
#include "date_time.h"
#include "aes128.h"
#include "connect_status.h"
#include "gatt_service.h"
#include "event_service.h"
#include <cstdio>

BleClient::BleClient() : ModelBle() {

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
    ble_task_ptr_->RegisterCtrlResultCallback([this](uint8_t pack_cmd, int code) {
        LOGD("BleClient::RegisterCtrlResultCallback pack_cmd:%02x, code:%d", pack_cmd, code);
        if(pack_cmd == (uint8_t)0x01){
            if(code == 0){
                last_heart_ms_ = GetCurrentTickMs();
                pin_check_flag_ = true;
            }else{
                pin_check_flag_ = false;
            }
        }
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

void BleClient::PubData(uint8_t cmd, const char* data, uint32_t len)
{
    SendData((uint8_t)0x01, cmd, data, len);
}

void BleClient::WorkThread() {

    while (thread_flag_)
    {
        if(!connect_flag_ && !broadcast_success_){
            if (BLE_SERVICE->BroadCast()) {
                LOGD("Broadcast btmg success");
                broadcast_success_ = true;  // 广播成功，等待连接
            }
        }

        // 未连接继续监听
        if(!connect_flag_){
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }

        // 连接成功，等待pin码验证
        if(connect_flag_ && !pin_check_flag_){
            auto cur_time_ms = GetCurrentTickMs();
            // pin码认证超时，主动断开设备连接
            if(cur_time_ms - connected_time_ms > 30000){
                LOGE("Pin check timeout, disconnect device");
                bt_manager_le_disconnect();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
            continue;
        }

        // 连接成功，pin码验证成功，开始监听心跳包
        if(connect_flag_ && pin_check_flag_){
            auto cur_time_ms = GetCurrentTickMs();

            // 心跳包超时，主动断开设备连接
            if(cur_time_ms - last_heart_ms_ > 31000){
                LOGE("Heartbeat timeout, disconnect device");
                bt_manager_le_disconnect();
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }
    }
}

bool BleClient::IsConnected(void) {
    return connect_flag_;
}

void BleClient::GatConnectCb(char *addr, gatts_connection_event_t event, int err) {
    if (event == BT_GATT_CONNECTION) {
        LOGD("gatt server Connected: %s", addr);
        connected_time_ms = GetCurrentTickMs();
        pin_check_flag_ = false;
        connect_flag_ = true;
        broadcast_success_ = false;


    } else if (event == BT_GATT_DISCONNECT) {
        LOGD("gatt server Disconnected: %s", addr);
        connect_flag_ = false;
        pin_check_flag_ = false;
        broadcast_success_ = false;

    } else {
        LOGD("gatt server event unkown.");
    }

    ConnectedStatus::bt_state = connect_flag_ ? 1 : 0; // 连接成功
    if(connect_flag_){
        EventBusService::Instance()->SendEvent(EV_BT_CONNECTED);
    }else{
        EventBusService::Instance()->SendEvent(EV_BT_DISCONNECTED);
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
    // if (p_data == nullptr || p_data_len <= 0) {
    //     LOGE("p_data is null or p_data_len is 0");
    // }

    // LOGI("send data package_type:%d,package_cmd:%d,p_data_len:%d", package_type, package_cmd, p_data_len);
    std::vector<LDBleSendPackage> data_vec;
    if(!LDParseData::pack_total_data(p_data, p_data_len, package_type, package_cmd, data_vec)){
        std::cout << "pack total data failed" << std::endl;
        return -1;
    }

    for(auto itor : data_vec){
        int data_len = itor.data_len;
        char* data = itor.data;
        
        // LOGI("ble send decrypt data:==========");
        // for (int i = 0; i < data_len; i++)
        // {
        //     printf("0x%02x, ", (uint8_t)(*(data + i)));
        // }
        // printf("\n");

        int ret = BLE_SERVICE->BtSendNotify(0x0010, data, data_len);
        if (ret != 0) {
            LOGE("send cmd %02x ERROR! cur_package_len:%d, error_ret:%d", package_cmd, data_len, ret);
            return -1;
        }
    }

    return 0;
}

void BleClient::SendAckData(uint8_t package_type, uint8_t package_cmd, uint8_t package_index, uint8_t package_total)
{
    LDBleHeader pack_header;
    pack_header.pack_type = package_type;
    pack_header.pack_cmd = package_cmd;
    pack_header.pack_id = package_index;
    pack_header.pack_total = package_total;

    LDBleSendPackage pack_data;
    LDParseData::pack_one_data(pack_header, nullptr, 0, 0, pack_data);
    int ret = BLE_SERVICE->BtSendNotify(0x0010, pack_data.data, pack_data.data_len);
    if (ret != 0) {
        LOGE("send cmd %02x ERROR! cur_package_len:%d, error_ret:%d", package_cmd, pack_data.data_len, ret);
    }
}

void BleClient::RecvData(char* p_data, int p_data_len) {
    // return;
    LDBleSubPackage sub_package;
    std::string err_msg;
    if(!LDParseData::parse_ble_data((uint8_t *)p_data, p_data_len, sub_package, err_msg)){
        LOGE("parse_ble_data err:%s", err_msg.c_str());
        return;
    }

    if(LDParseData::IsAckPack(sub_package)){
        return;
    }

    // 发送ACK包
    SendAckData(sub_package.pack_header.pack_type, sub_package.pack_header.pack_cmd, sub_package.pack_header.pack_id, sub_package.pack_header.pack_total);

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
    recv_data.resize(max_len+1);

    int buff_len = 0;
    for(auto pack_itor : recv_total_package.data_map){
        int cur_len = pack_itor.second.data_len;

        memcpy((void *)(recv_data.data() + buff_len), pack_itor.second.data, cur_len);
        buff_len += cur_len;
    }

    // LOGI("recv data:==========");
    // for (int i = 0; i < buff_len; i++)
    // {
    //     printf("0x%02x, ", (uint8_t)(*(recv_data.data() + i)));
    // }
    // printf("\n");

    std::string str = std::string(recv_data.data(), buff_len);
    LOGD("recv package: str %s", str.c_str());

    /*** TEST 0X01 0Xfe***/
    // if(recv_total_package.pack_cmd == (uint8_t)0xFE){
    //     LOGD("recv package");
    //     std::string str_test = "{\"test\":\"12111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111145\"}";

    //     SendData((uint8_t)0x01, (uint8_t)0xFE, str_test.c_str(), str_test.length());
    //     return;
    // }
    
    ble_task_ptr_->RecvMessageProcessor(recv_total_package.pack_type, recv_total_package.pack_cmd, (uint8_t *)recv_data.data(), buff_len);
    return;
}