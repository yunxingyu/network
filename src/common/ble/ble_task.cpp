#include "ble_task.h"
#include "date_time.h"
#include "status_manager_service.h"
#include "dev_model_status.h"
#include "business_service.h"
#include <nlohmann/json.hpp>
#include "ble_file_transfer.h"
#include "file_utils.h"

namespace {

// 遥控建图类指令的高频速度帧（*_PROCESS 态）不回 {"state":x}：
// 与 LD_BLE_CMD_CTL_REMOTE 同理，无确认意义；每条回执占用一个 BLE 通知
//（约 100~150ms 链路时间），在禁区/倒草区/电子桥/边界编辑页面会与 0x33
// 建图路径包争用同一个发送队列，实测把路径包排队 1~2.5s，App 端机器位置
// 与轨迹刷新明显滞后。
bool IsHighFreqRemoteProcessCmd(const LDCtrlCmd::ProtocolAnyType &protocol_data) {
    if (auto *data = std::get_if<LDCtrlCmd::ForbidMappingCtrl>(&protocol_data)) {
        return data->state == BuildMappingStr[REMOTE_BUILD_FORBID_PROCESS];
    }
    if (auto *data = std::get_if<LDCtrlCmd::DumpMappingCtrl>(&protocol_data)) {
        return data->state == BuildDumpStr[REMOTE_BUILD_DUMP_PROCESS];
    }
    if (auto *data = std::get_if<LDCtrlCmd::BridgeMappingCtrl>(&protocol_data)) {
        return data->state == BuildBridgeStr[REMOTE_BUILD_BRIDGE_PROCESS];
    }
    if (auto *data = std::get_if<LDCtrlCmd::BorderMappingCtrl>(&protocol_data)) {
        return data->state == BuildBorderStr[REMOTE_BUILD_BORDER_PROCESS];
    }
    return false;
}

} // namespace

BleTask::BleTask() : protocol_covert_ptr_(std::make_shared<Protocol::ProtocolCovert>()) {

    StatusManagerService::Instance()->RegisterStatusReportCallback(EU_PlatformType::BLE_PLATFORM, [this](nlohmann::json &root_json) {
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

    // TODO: 仅蓝牙指令处理 不支持网络指令的 无需内部转换
    if (byte_cmd == LdBleByteCmd::LD_BLE_CMD_REQ_CERT) {
        LOGD("start req_cert");
        SendCert();
        ReportCommandResult(package_type, byte_cmd, 1);
        return;
    }

    if (byte_cmd == LdBleByteCmd::LD_BLE_CMD_REQ_SEND_FILE) {
        LOGD("start req_send_file");
        BLE_FILE_TRANSFER->ReqSendFileHandle(std::string((char *)recv_buf, buf_len), buf_len);
        ReportCommandResult(package_type, byte_cmd, 1);
        return;
    }

    // 指令查表，消息处理
    auto itor = ble_protocol_map.find(static_cast<LdBleByteCmd>(byte_cmd));
    if (itor != ble_protocol_map.end()) {
        auto iot_cmd = itor->second;

        // 数据转换：JSON格式
        LDCtrlCmd::ProtocolAnyType protocol_data;
        LOGW("iot_cmd[%d],EU_ProtocolCovertType[%d],recv_buf[%d]:%.*s",iot_cmd,Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON,buf_len,buf_len,(char *)recv_buf);
        if (protocol_covert_ptr_->CovertToProtocolData(iot_cmd, Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON, (char *)recv_buf, buf_len, protocol_data) == false) {
            LOGE("ble data covert json failed");
            return;
        }

        // 遥控建图类高频速度帧不回执，避免挤占 0x33 建图路径包的发送队列
        const bool is_high_freq_process = IsHighFreqRemoteProcessCmd(protocol_data);

        // 执行
        auto exec_func = [&](auto &&arg) {
            int ret = BusinessService::Instance()->exec_handle(arg);
            if (byte_cmd == LdBleByteCmd::LD_BLE_CMD_BUILD_MAPPING) {
                LOGD("byte_cmd[%d]", byte_cmd);
                return;
            }
            // 遥控类命令不发送 Result（高频实时控制，无确认意义，节省1个BLE通知=100ms）
            if (!is_high_freq_process &&
                byte_cmd != LdBleByteCmd::LD_BLE_CMD_CTL_REMOTE &&
                byte_cmd != LdBleByteCmd::LD_BLE_CMD_CTL_REMOTE_EXIT &&
                byte_cmd != LdBleByteCmd::LD_BLE_CMD_MOW_REMOTE) {
                ReportCommandResult(package_type, byte_cmd, ret);
            }
        };
        std::visit(exec_func, protocol_data);
    }else{
        /* code */
        LOGE("ble cmd data error. byte_cmd:%d(0x%x)", byte_cmd, byte_cmd);
    }
    
}

void BleTask::ReportCommandResult(uint8_t package_type, uint8_t package_cmd, int code) {
    if (package_cmd == LD_BLE_CMD_DISTRIBUTION_NETWORK) {
        LOGD("current cmd_id[%d], don`t need reply", package_cmd);
        return;
    }

    nlohmann::json root_json;
    root_json = {{"state", code}};

    if (ble_ctrl_rst_cb_) {
        ble_ctrl_rst_cb_(package_cmd, code);
    }

    std::string str_state = root_json.dump();
    int ret = send_data_cb_(PACKAGE_TYPE_CMD_CTL, package_cmd, (char *)str_state.c_str(), str_state.size());
    LOGD("BleTask::ReportCommandResult. send ret:%d package_cmd:%02x, code:%d", ret, package_cmd, code);
}

void BleTask::UpdateStatus(nlohmann::json& root_json) {
    std::string str_state = "";
    str_state = root_json.dump(); // 不用管分包。 send_data_cb_ 里面做了处理。
    auto ret = send_data_cb_(PACKAGE_TYPE_CMD_CTL, LD_BLE_CMD_STATUS_REPORTED,
                             (char *)str_state.c_str(), str_state.size());
    LOGD("BleTask::UpdateStatus. send ret:%d root_json_size:%d root_json:%s", ret, str_state.size(), str_state.c_str());
}

void BleTask::SendCert() {
    std::string file_path = "/oem/bin/sys_data/factory/machine_info.json";
    Json::Value root;
    if (FileUtils::FileExist(file_path) == false) {
        LOGE("Production accident factory error!!!!");
        return;
    }
    if (JsoncppParseRead().ReadFileToJson(file_path, root) == false) {
        LOGE("Read json from file %s failed", file_path);
        return;
    }
    
    std::string aws_iot_cert_file;
    if (root.isMember("aws_iot_cert_file") && root["aws_iot_cert_file"].isString()) {
        aws_iot_cert_file = root["aws_iot_cert_file"].asString();
        LOGI("aws_iot_cert_file:%s\n", aws_iot_cert_file.c_str());
        char cert_str[2048] = {0};
        int cert_len = FileUtils::GetFileSize(aws_iot_cert_file);
        FileUtils::ReadBinaryFile(aws_iot_cert_file.c_str(), cert_str, cert_len);
        char send_cert_factory_reset[33] = "";
        memcpy(send_cert_factory_reset, cert_str + 31, 32);
        Json::Value cert;
        cert["cert"] = send_cert_factory_reset;
        send_data_cb_(PACKAGE_TYPE_CMD_CTL, LdBleByteCmd::LD_BLE_CMD_REQ_CERT, (char *)cert.toStyledString().c_str(), cert.toStyledString().size());
    }
}
