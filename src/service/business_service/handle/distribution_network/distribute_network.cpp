#include "distribute_network.h"
#include "ld_log.h"
#include "model_manager.h"
#include "http_client.h"
#include "network_config.h"
#include "dev_param_info.h"
#include "event_service.h"

DistributeNet::DistributeNet()
{

}

void DistributeNet::OnInit()
{

}

int DistributeNet::exec_handle(LDCtrlCmd::DistributionNet& data)
{
    LOGI("start distribution network. ssid:[%s] password:[%s]", data.ssid.c_str(), data.password.c_str());
    // return 0;
    // 发送事件
    EventBusService::Instance()->SendEvent(EV_BT_DISTRIBUTION_NETWORK);
    // 发送语音"开始配对"
    EventBusService::Instance()->SendEvent(EV_BT_CONNECTING);
    
    if(data.ssid.empty() || data.password.empty()){
        LOGE("ssid or password is empty");
        return -1;
    }
    //停止IOT连接
    auto iot_net_model = ModelManager::Instance()->IotNetWorkModel();
    if(iot_net_model){
        iot_net_model->Stop();
    }
    auto rett = NetworkConfig::Instance()->DistributionNet(data.ssid, data.password);
    if(rett != 0)
    {
        LOGE("connect sta network failed. rett:%d", rett);
        return -1;
    }
    // 启动IOT
    iot_net_model->Start();
    // 发送语音"配对成功"
    EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_SUCCESS);
    LOGD("connect sta network success ... ");
    return 1;
}