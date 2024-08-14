#include "task_execute.h"
#include "parse_message.h"
#include "service_manager.h"
#include "aws_iot_define.h"
#include "connect_status.h"
#include "dev_param_info.h"
#include <ctime>
namespace Aws{

namespace Iot{

TaskExecute::TaskExecute(std::shared_ptr<Net::MqttClient> mqtt_client_ptr, std::shared_ptr<ServiceManager> service_manager_ptr)
{
    mqtt_client_ptr_ = mqtt_client_ptr;
    service_manager_ptr_ = service_manager_ptr;
    protocol_covert_ptr_ = std::make_shared<Protocol::ProtocolCovert>();

    // TODO: 注册MQTT回调
    mqtt_client_ptr_->RegisterConnectionCallback([this](bool isConnected){
        ConnectedCallBack(isConnected);
    });
    mqtt_client_ptr_->RegisterMessageCallback([this](const std::string& topic, const std::string& message){
        ReceiveAwsMessage(topic, message);
    });

    // TODO: 注册回调
    service_manager_ptr_->RegisterStatusReportCallback(EU_PlatformType::IOT_PLATFORM, [this](nlohmann::json& root_json){
        PubStatus(root_json);
    });

    // TODO: 初始化定时器，判断APP是否在线
    common_timer_ptr_ = std::make_shared<CommonTimer>([&](){
        is_app_online_ = false;
        std::cout << "app offline" << std::endl;
        ConnectedStatus::app_active = 0;
    },30);
}

TaskExecute::~TaskExecute() 
{
    is_stop_thread_ = true;
}

void TaskExecute::ReceiveAwsMessage(const std::string& topic, const std::string& msg)
{
    std::string str_cmd;
    std::string json_data;
    auto [bRet, error_msg] = JsonParse::ParseServiceMessageToJson(msg, DevParamInfo::user_id(), str_cmd, json_data);
    if (!bRet)
    {
        std::cout << "parse service message failed, error msg: " << error_msg << std::endl;
        return;
    }

    // 响应
    std::string str_state = JsonParse::ParseReplyStateMessage(str_cmd);
    mqtt_client_ptr_->Publish(PLATFORM_PARAM->ReplyTopic(), str_state);

    if(str_cmd == "app_state"){
        is_app_online_ = true;
        ConnectedStatus::app_active = 1;
        common_timer_ptr_->Start(30);
        return;
    }

    auto itor = protocol_map.find(str_cmd);
    if(itor != protocol_map.end()){
        auto iot_cmd = itor->second;
        Protocol::ProtocolAnyType protocol_data;
        bool bRet = protocol_covert_ptr_->CovertToProtocolData(iot_cmd, Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON,
            json_data.c_str(), std::strlen(json_data.c_str()), protocol_data);

        if(bRet){
            // 协议转换失败
            std::string str_state = JsonParse::ParseReplyCodeMessage(str_cmd, 100);
            mqtt_client_ptr_->Publish(PLATFORM_PARAM->ReplyTopic(), str_state);
            return;
        }

        // 执行
        auto exec_func = [&](auto&& arg) {
            int ret = service_manager_ptr_->exec_service(arg);
            std::string str_state = JsonParse::ParseReplyCodeMessage(str_cmd, ret);
            mqtt_client_ptr_->Publish(PLATFORM_PARAM->ReplyTopic(), str_state);
        };
        std::visit(exec_func, protocol_data);

    }
    
    return;
}

void TaskExecute::ConnectedCallBack(bool connected)
{
    std::cout << "connected: " << connected << std::endl;
    ConnectedStatus::iot_state = connected ? 1 : 0;
}


void TaskExecute::PubStatus(nlohmann::json &root_json)
{
    if(mqtt_client_ptr_){
        std::string str_state = JsonParse::ParseUpdateStatusMessage(root_json);

        mqtt_client_ptr_->Publish(PLATFORM_PARAM->PropertyTopic(), str_state);
    }
}

} // namespace Iot
} // namespace Aws