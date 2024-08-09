#include "task_execute.h"
#include "parse_message.h"
#include "platform_param.h"
#include "service_manager.h"
#include "aws_iot_define.h"
#include <ctime>
namespace Aws{

namespace Iot{

TaskExecute::TaskExecute(std::shared_ptr<Net::MqttClient> mqtt_client_ptr, std::shared_ptr<ServiceManager> service_manager_ptr)
{
    mqtt_client_ptr_ = mqtt_client_ptr;
    service_manager_ptr_ = service_manager_ptr;
    protocol_covert_ptr_ = std::make_shared<Protocol::ProtocolCovert>();

    // 注册MQTT回调
    mqtt_client_ptr_->RegisterConnectionCallback([this](bool isConnected){
        ConnectedCallBack(isConnected);
    });
    mqtt_client_ptr_->RegisterMessageCallback([this](const std::string& topic, const std::string& message){
        ReceiveAwsMessage(topic, message);
    });

    // 定时器 判断APP是否在线
    common_timer_ptr_ = std::make_shared<CommonTimer>([&](){
        is_app_online_ = false;
        std::cout << "app offline" << std::endl;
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
    auto [bRet, error_msg] = JsonParse::ParseServiceMessageToJson(msg, PlatFormParam::GetInstance()->UserId(), str_cmd, json_data);
    if (!bRet)
    {
        std::cout << "parse service message failed, error msg: " << error_msg << std::endl;
        return;
    }

    // 响应
    std::string str_state = JsonParse::ParseReplyStateMessage(str_cmd);
    mqtt_client_ptr_->Publish(PLATFORM_PARAM->ReplyTopic(), str_state);

    if(str_cmd == "app_state"){
        if(!is_app_online_){
            /*获取所有参数、状态*/
        }
        is_app_online_ = true;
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
            service_manager_ptr_->exec_service(arg);
        };
        std::visit(exec_func, protocol_data);

    }
    
    return;
}

void TaskExecute::ConnectedCallBack(bool connected)
{
    if(connected && is_app_online_) {
       /*获取所有参数、状态*/
   }
}


// void TaskExecute::PubAllParamater()
// {
    // if(!service_manager_ptr_){
    //     std::cout << "service_manager_ptr_ is null" << std::endl;
    //     return;
    // }
    // auto param_service = service_manager_ptr_->GetService(PARAM_MANAGER_OBJ);
    // if(!param_service){
    //     std::cout << "param_service is null" << std::endl;
    //     return;
    // }

    // std::list<ParamProtocol::ParamAnyType> param_lst;
    // static_cast<ParamManager*>(param_service.get())->GetAllParam(param_lst);

    // //解析
    // PubParamater(param_lst);
// }

// void TaskExecute::PubChangedParamater(std::list<ParamProtocol::ParamAnyType>& param_lst)
// {
//     if(mqtt_client_ptr_->IsConnected() && is_app_online_){
//         PubParamater(param_lst);
//     }
// }

// void TaskExecute::PubParamater(std::list<ParamProtocol::ParamAnyType>& param_lst)
// {
//     // nlohmann::json root_json = {{"generation",2}};
//     // std::time_t result = std::time(nullptr);
//     // root_json["timestamp"] = result;

//     // auto func = [&](auto&& arg) {
//     //     nlohmann::json node_json = ParamCovert::to_json(arg);
//     //     root_json.merge_patch(node_json);
//     // };

//     // for(auto& param : param_lst){
//     //     std::visit(func, param);
//     // }
// }

} // namespace Iot
} // namespace Aws