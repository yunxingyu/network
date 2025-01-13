#include "distribute_network.h"
#include "dev_param_info.h"
#include "event_service.h"
#include "http_client.h"
#include "ld_log.h"
#include "model_manager.h"
#include "network_config.h"

DistributeNet::DistributeNet() {
}

void DistributeNet::OnInit() {
}

int DistributeNet::exec_handle(LDCtrlCmd::DistributionNet &data) {
    LOGI("start distribution network. ssid:[%s], password:[%s]", data.ssid.c_str(), data.password.c_str());
    // 发送事件
    EventBusService::Instance()->SendEvent(EV_BT_DISTRIBUTION_NETWORK);
    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTING);

    if (data.ssid.empty() || data.password.empty()) {
        LOGE("ssid or password is empty");
        return DISTRIBUT_NET_RESULT::DISTRIBUT_NET_INVALID_FIELD;
    }

    // 停止IOT连接
    auto iot_net_model = ModelManager::Instance()->IotNetWorkModel();
    if (iot_net_model) {
        iot_net_model->Stop();
    }

    auto rett = NetworkConfig::Instance()->DistributionNet(data.ssid, data.password);
    if (rett == 0) {
        // 启动IOT
        iot_net_model->Start();
        // 发送语音"配对成功"
        EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_SUCCESS);
        LOGD("connect sta network success ... ");
        return DISTRIBUT_NET_RESULT::DISTRIBUT_NET_SUCCESS;
    }
    LOGE("connect sta network failed. rett:%d", rett);
    return DISTRIBUT_NET_RESULT::DISTRIBUT_NET_CONFIG_TIMEOT;
}