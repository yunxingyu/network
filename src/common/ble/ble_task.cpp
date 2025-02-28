#include "ble_task.h"
#include "date_time.h"
#include "status_manager_service.h"
#include "dev_model_status.h"
#include "business_service.h"
#include <nlohmann/json.hpp>

BleTask::BleTask() {
    protocol_covert_ptr_ = std::make_shared<Protocol::ProtocolCovert>();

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
    // 指令查表，消息处理
    auto itor = ble_protocol_map.find(static_cast<LdBleByteCmd>(byte_cmd));
    if (itor != ble_protocol_map.end()) {
        auto iot_cmd = itor->second;

        // 数据转换：JSON格式
        LDCtrlCmd::ProtocolAnyType protocol_data;
        LOGW("iot_cmd[%d],EU_ProtocolCovertType[%d],recv_buf[%d]:%s",iot_cmd,Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON,buf_len,(char *)recv_buf);
        if (protocol_covert_ptr_->CovertToProtocolData(iot_cmd, Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON, (char *)recv_buf, buf_len, protocol_data) == false) {
            LOGE("ble data covert json failed");
            return;
        }

        // 执行
        auto exec_func = [&](auto &&arg) {
            int ret = BusinessService::Instance()->exec_handle(arg);
            ReportCommandResult(package_type, byte_cmd, ret);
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

    if(ble_ctrl_rst_cb_){
        ble_ctrl_rst_cb_(package_cmd, code);
    }

    std::string str_state = root_json.dump();
    send_data_cb_(PACKAGE_TYPE_CMD_CTL, package_cmd, (char *)str_state.c_str(), str_state.size());
}

void BleTask::UpdateStatus(nlohmann::json& root_json) {
    // bool bPrint22 = false;
    // if (root_json.contains("robot_sta") || 
    //     root_json.contains("map_sta")) {
    //     bPrint22 = true;
    // }
#if 0
    std::string str_state = "";
    str_state = root_json.dump(); // 不用管分包。 send_data_cb_ 里面做了处理。
    auto ret = send_data_cb_(PACKAGE_TYPE_CMD_CTL, LD_BLE_CMD_STATUS_REPORTED,
                             (char *)str_state.c_str(), str_state.size());
    if (bPrint22) {
        LOGD("BleTask::UpdateStatus. send ret:%d root_json_size:%d root_json:%s",
             ret, str_state.size(), str_state.c_str());
    }
#else
    nlohmann::json root_json_temp;
    for (const auto &element : root_json.items()) { // 分包发送
        nlohmann::json tttt;
        tttt[element.key()] = element.value();
        auto str_state = tttt.dump();
        if (str_state.size() > MAX_PACK_DATA_LEN) {
            LOGE("BleTask::UpdateStatus. too long.  str_state:%d str_state:%s",
                 str_state.size(), str_state.c_str()); // 单个元素太长，输出一句log
        }

        int sizeTemp = root_json_temp.dump().size() + str_state.size();
        if (sizeTemp > (MAX_PACK_DATA_LEN - 2)) {
            auto ret = send_data_cb_(PACKAGE_TYPE_CMD_CTL, LD_BLE_CMD_STATUS_REPORTED,
                                     (char *)root_json_temp.dump().c_str(), root_json_temp.dump().size());
            SleepMs(5);
            LOGD("BleTask::UpdateStatus. 0000 send ret:%d root_json_size:%d root_json:%s",
                 ret, root_json_temp.dump().size(), root_json_temp.dump(4).c_str());
            root_json_temp.clear();
            root_json_temp[element.key()] = element.value(); // 发完后要赋值。
            continue;
        }
        root_json_temp[element.key()] = element.value();
    }
    if (root_json_temp.dump().size() > 2) {
        auto ret = send_data_cb_(PACKAGE_TYPE_CMD_CTL, LD_BLE_CMD_STATUS_REPORTED,
                                 (char *)root_json_temp.dump().c_str(), root_json_temp.dump().size());
        LOGD("BleTask::UpdateStatus. 1111 send ret:%d root_json_size:%d root_json:%s",
             ret, root_json_temp.dump().size(), root_json_temp.dump(4).c_str());
    }
    return;
#endif
    return;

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

    send_data_cb_(PACKAGE_TYPE_CMD_CTL, LD_BLE_CMD_STATUS_REPORTED, char_status, 11);
}
