#include "distribute_network.h"
#include "dev_param_info.h"
#include "event_service.h"
#include "http_client.h"
#include "ld_log.h"
#include "date_time.h"
#include "model_manager.h"
#include "network_config.h"
#include "ld_ble_protocol.h"
#include <nlohmann/json.hpp>
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"

DistributeNet::DistributeNet() {
}

void DistributeNet::OnInit() {
}

int DistributeNet::exec_handle(LDCtrlCmd::DistributionNet &data) {
    // TODO:这里不要阻塞蓝牙

    LOGI("start distribution network. ssid:[%s], password:[%s]", data.ssid.c_str(), data.password.c_str());
    // 发送事件
    EventBusService::Instance()->SendEvent(EV_BT_DISTRIBUTION_NETWORK);
    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTING);

    if (data.ssid.empty() || data.password.empty()) {
        LOGE("ssid or password is empty");
        return DISTRIBUT_NET_RESULT::DISTRIBUT_NET_INVALID_FIELD;
    }

    ssid = data.ssid.c_str();
    pwd = data.password.c_str();

    StartDistributeNet();
    return 0;
}

void DistributeNet::StartDistributeNet() {
    if (distribution_thread_status_) {
        StopDistributeNet();
    }
    if (distribution_thread_status_ == false) {
        LOGD("DistributeNet::StartDistributeNet");
        distribution_thread_status_ = true;
        distribution_thread_ = std::thread(std::bind(&DistributeNet::DistributeNetThread, this));
    }
}

void DistributeNet::StopDistributeNet() {
    if (distribution_thread_status_) {
        LOGD("DistributeNet::StopDistributeNet");
        distribution_thread_status_ = false;
        if (distribution_thread_.joinable()) {
            distribution_thread_.join();
        }
    }
}

void DistributeNet::ReplyResult(uint8_t result) {
    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj && distribution_thread_status_) {
        Json::Value data;
        data["state"] = result;
        Json::FastWriter writer;
        std::string json_string = writer.write(data);
        ble_obj->PubData(LD_BLE_CMD_DISTRIBUTION_NETWORK, (char *)json_string.c_str(), json_string.size());
    }
}

void DistributeNet::DistributeNetThread() {
    LOGD("DistributeNet::DistributeNetThread()");

    uint64_t start_time_ms = NowMs();
    uint64_t distribution_timeout = 3 * 60 * 1000;

    // 停止IOT连接
    auto iot_net_model = ModelManager::Instance()->IotNetWorkModel();
    if (iot_net_model) {
        iot_net_model->Stop();
    }

    NetworkConfig::Instance()->DistributionNet(ssid, pwd);
    return; // 在NetworkConfig会回复，所以这里直接返回，

    auto rett = NetworkConfig::Instance()->DistributionNet(ssid, pwd);
    if (rett == 0) {
        // 启动IOT
        iot_net_model->Start();
        LOGD("connect sta network success ... ");
        ReplyResult(DISTRIBUT_NET_RESULT::DISTRIBUT_NET_WIFI_CONFIG_OK);

        while (distribution_thread_status_ && NowMs() - start_time_ms < distribution_timeout) {
            if (iot_net_model->IsConnected()) {
                LOGD("mqtt5 connect success");
                EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_SUCCESS);
                ReplyResult(DISTRIBUT_NET_RESULT::DISTRIBUT_NET_SUCCESS);
                break;
            }
        }
        
    } else if (rett == DISTRIBUT_NET_RESULT::DISTRIBUT_NET_ROUTE_ERROR) {
        LOGW("wifi ssid or passwd input incorrect");
        ReplyResult(DISTRIBUT_NET_RESULT::DISTRIBUT_NET_ROUTE_ERROR);
        
    } else {
        LOGE("connect sta network failed. rett:%d", rett);
        ReplyResult(DISTRIBUT_NET_RESULT::DISTRIBUT_NET_CONFIG_TIMEOT);
    }
}