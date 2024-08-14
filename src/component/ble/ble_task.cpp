#include "ble_task.h"
#include "protocol_define.h"
#include "date_time.h"

BleTask::BleTask(std::shared_ptr<ServiceManager> service_manager_ptr) {
    service_manager_ptr_ = service_manager_ptr;
    protocol_covert_ptr_ = std::make_shared<Protocol::ProtocolCovert>();

    service_manager_ptr_->RegisterStatusReportCallback(EU_PlatformType::IOT_PLATFORM, [this](nlohmann::json& root_json){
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

void BleTask::RecvMessageProcessor(uint8_t package_type, uint8_t byte_cmd, uint8_t *recv_buf, uint16_t buf_len) {
    if (package_type == PACKAGE_TYPE_ACK_CTL) {
        return;
    }

    send_data_cb_(PACKAGE_TYPE_ACK_CTL, byte_cmd, nullptr, 0);

    // 心跳包处理
    if (byte_cmd == LdBleByteCmd::LD_BLE_CMD_CHECK_ONLINE_HEARTBEAT) {
        update_heart_time_cb_(NowMs());
        return;
    }

    LOGD("BleTask::RecvMessageProcessor:package_type:%d,byte_cmd:%d,buf_len:%d", package_type,byte_cmd,buf_len);
    // 指令查表，消息处理
    auto itor = ble_protocol_map.find(static_cast<LdBleByteCmd>(byte_cmd));
    if (itor != ble_protocol_map.end()) {
        auto iot_cmd = itor->second;

        // 数据转换：JSON格式
        Protocol::ProtocolAnyType protocol_data;
        if (protocol_covert_ptr_->CovertToProtocolData(iot_cmd, Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON, (char *)recv_buf, buf_len, protocol_data) == false) {
            LOGE("ble data covert json failed");
            return;
        }

        // 执行
        auto exec_func = [&](auto&& arg) {
            int ret = service_manager_ptr_->exec_service(arg);
            ReportCommandResult(package_type, byte_cmd, ret);
        };
        std::visit(exec_func, protocol_data);
    }
}

void BleTask::ReportCommandResult(uint8_t package_type, uint8_t package_cmd, int code) {
    Json::Value root;
    root["code"] = code;
    send_data_cb_(PACKAGE_TYPE_CMD_CTL, package_cmd, (char *)root.toStyledString().c_str(), root.toStyledString().size());
}

void BleTask::UpdateStatus(nlohmann::json& root_json) {
    // TODO:需要做数据筛选
    // std::string str_state = root_json.dump();
    // send_data_cb_(PACKAGE_TYPE_CMD_CTL, LdBleByteCmd::LD_BLE_CMD_UPDATE_STATUS, (char *)str_state.c_str(), str_state.size());
}