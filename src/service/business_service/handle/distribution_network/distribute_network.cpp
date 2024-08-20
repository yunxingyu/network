#include "distribute_network.h"
#include "ld_log.h"
#include "model_manager.h"
#include "http_client.h"
#include "http_util.h"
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
    // 发送事件
    EventBusService::Instance()->SendEvent(EV_BT_DISTRIBUTION_NETWORK);
    // 发送语音"开始配对"
    EventBusService::Instance()->SendEvent(EV_BT_CONNECTING);
    
    if(data.ssid.empty() || data.password.empty()){
        return -1;
    }
    //停止IOT连接
    auto iot_net_model = ModelManager::Instance()->IotNetWorkModel();
    if(iot_net_model){
        iot_net_model->Stop();
    }
    if(!NetworkConfig::Instance()->ConnectStaNet(data.ssid, data.password))
    {
        LOGE("connect sta network failed");
        return -1;
    }
    // 验证sn/user_id是否合法
    int ret = UserAuthentication(data.user_id);
    if(ret != 0){
        LOGE("user authentication failed: %d", ret);
        return -1;
    }

    // 设置user_id
    DevParamInfo::user_id = data.user_id;

    // 发送语音"配对成功"
    EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_SUCCESS);
    return 0;
}

int DistributeNet::UserAuthentication(int user_id)
{
    Net::HttpClient client;
    std::string url_prefix = LD_URL_PREFIX;
    std::string sn = DevParamInfo::dev_sn;
    std::string verification_token = HttpUtil::get_ld_token(sn);

    nlohmann::json query_param = {{"user_id", user_id}, {"sn", sn}, {"verification_token", verification_token}};
    std::cout << query_param.dump() << std::endl;

    std::string bind_url = url_prefix + "/api/dev/device/bind";
    std::string response = "";
    int ret = client.SendPostRequest(bind_url, {}, query_param.dump(), response, 10, "");
    if(ret == 0){
        std::cout << response << std::endl;
    }else {
        return ret;
    }

    return 0;
}