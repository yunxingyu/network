#include "ble_task.h"
#include "date_time.h"
#include "status_manager_service.h"
#include "dev_model_status.h"
#include "business_service.h"
#include <nlohmann/json.hpp>

BleTask::BleTask() {
    protocol_covert_ptr_ = std::make_shared<Protocol::ProtocolCovert>();

    StatusManagerService::Instance()->RegisterStatusReportCallback(EU_PlatformType::BLE_PLATFORM, [this](nlohmann::json& root_json){
        UpdateStatus(root_json);
    });
}

BleTask::~BleTask() {}

void BleTask::RegisterSendDataCallback(BleSendDataCallBack cb) {
    send_data_cb_ = cb;
}

void BleTask::RegisterUpdateHeartTimeCallback(BleUpdateHeartTimeCallBack cb) {
    update_heart_time_cb_ = cb;
}

void BleTask::RegisterCtrlResultCallback(std::function<void(uint8_t, int)> cb)
{
    ble_ctrl_rst_cb_ = cb;
}

void BleTask::RecvMessageProcessor(uint8_t package_type, uint8_t byte_cmd, uint8_t *recv_buf, uint16_t buf_len) {
    if (package_type == PACKAGE_TYPE_ACK_CTL) {
        return;
    }

    // if(send_data_cb_){
    //     send_data_cb_(PACKAGE_TYPE_ACK_CTL, byte_cmd, nullptr, 0);
    // }

    // 心跳包处理
    if (byte_cmd == LdBleByteCmd::LD_BLE_CMD_CHECK_ONLINE_HEARTBEAT) {
        update_heart_time_cb_(NowMs());
        return;
    }

    // // 指令查表，消息处理
    auto itor = ble_protocol_map.find(static_cast<LdBleByteCmd>(byte_cmd));
    if (itor != ble_protocol_map.end()) {
        auto iot_cmd = itor->second;

        LOGI("BLE::iot_cmd:%d", (int)iot_cmd);

        // 数据转换：JSON格式
        LDCtrlCmd::ProtocolAnyType protocol_data;
        if (protocol_covert_ptr_->CovertToProtocolData(iot_cmd, Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON, (char *)recv_buf, buf_len, protocol_data) == false) {
            LOGE("ble data covert json failed");
            return;
        }

        // 执行
        auto exec_func = [&](auto&& arg) {
            int ret = BusinessService::Instance()->exec_handle(arg);
            ReportCommandResult(package_type, byte_cmd, ret);
        };
        std::visit(exec_func, protocol_data);
    }
}

void BleTask::ReportCommandResult(uint8_t package_type, uint8_t package_cmd, int code) {
    nlohmann::json root_json;
    root_json = {{"code", code}};

    if(ble_ctrl_rst_cb_){
        ble_ctrl_rst_cb_(package_cmd, code);
    }

    std::string str_state = root_json.dump();
    send_data_cb_(PACKAGE_TYPE_CMD_CTL, package_cmd, (char *)str_state.c_str(), str_state.size());
}

void BleTask::UpdateStatus(nlohmann::json& root_json) {
    // TODO:需要做数据筛选    
    // LOGD("BleTask::UpdateStatus===%s", root_json.dump().c_str());

    static DevModelStatus::EU_DevModel dev_model;
    static DevModelStatus::EU_MappingStatus mapping_type;
    static uint64_t time_stamp = 0;
    static int factory_reset = 0;

    bool bPrint = false;
    if (root_json.contains("mode")) {
        dev_model = root_json["mode"];
        bPrint = true;
    }
    if(root_json.contains("mapping_status")){
        mapping_type = root_json["mapping_status"];
        bPrint = true;
    }
    if(root_json.contains("factory_reset")){
        factory_reset = root_json["factory_reset"].get<int>();
    }
    if (root_json.contains("time_stamp")) {
        time_stamp = root_json["time_stamp"].get<uint64_t>();
    }

    if(bPrint){
        LOGD("BleTask::UpdateStatus=== mode:%d, mapping_status:%d, factory_reset:%d, time_stamp:%lu", (int)dev_model, (int)mapping_type, factory_reset, time_stamp);
    }

    char char_status [11] = {0};
    char_status[0] = (char)dev_model;
    char_status[1] = (char)mapping_type;
    if(factory_reset == 0){
        char_status[2] = (char)0x00;
    }else{
        char_status[2] = (char)0x01;
    }
    memcpy(char_status + 3, (char *)&time_stamp, sizeof(time_stamp));

    send_data_cb_((uint8_t)0x01, (uint8_t)0xff, char_status, 11);
}
