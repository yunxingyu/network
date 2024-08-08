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
    
    parse_handle_ptr_ = std::make_shared<ServiceProtocol::ParseHandle>(service_manager_ptr);

    mqtt_client_ptr_->RegisterConnectionCallback([this](bool isConnected){
        ConnectedCallBack(isConnected);
    });
    mqtt_client_ptr_->RegisterMessageCallback([this](const std::string& topic, const std::string& message){
        ReceiveAwsMessage(topic, message);
    });
    // 参数变动回调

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