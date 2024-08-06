#include "task_execute.h"
#include "parse_message.h"
#include "platform_param.h"
#include "service_manager.h"

namespace Aws{

namespace Iot{

TaskExecute::TaskExecute(std::shared_ptr<AwsMqttClient> mqtt_client_ptr) : mqtt_client_ptr_(mqtt_client_ptr)
{
    hand_map_ = {
        {"volume_ctl", std::bind(AwsHandle::volume_set_handle, this, std::placeholders::_1)},
        {"voice_set", std::bind(AwsHandle::volume_set_handle, this, std::placeholders::_1)}
    };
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
    mqtt_client_ptr_->Publish(PlatFormParam::GetInstance()->ReplyTopic(), str_state);

    if(str_cmd == "app_state"){
        return;
    }

    if(executing_task_set_.find(str_cmd) != executing_task_set_.end()){
        // 重复指令
        std::string str_msg = JsonParse::ParseReplyCodeMessage(str_cmd, 100);
        mqtt_client_ptr_->Publish(PlatFormParam::GetInstance()->ReplyTopic(), str_msg);
        return;
    }

    executing_task_set_.insert(str_cmd);

    ServiceData data;
    data.cmd = str_cmd;
    data.msg = json_data;
    message_queue_.push_back(data);
    return;
}

void TaskExecute::ConnectedCallBack(bool connected)
{
    if(!connected){
        executing_task_set_.clear();
        message_queue_.clean();
    }else {
        PubAllParamater();
    }
}

void TaskExecute::HandleThread()
{
    while (!is_stop_thread_)
    {
        ServiceData data;
        if(message_queue_.pop_wait(data, 5000)){
            auto itor = hand_map_.find(data.cmd);
            if(itor != hand_map_.end()){

                int code = itor->second(data.msg);
                std::string str_msg = JsonParse::ParseReplyCodeMessage(data.cmd, code);
                mqtt_client_ptr_->Publish(PlatFormParam::GetInstance()->ReplyTopic(), str_msg);
                executing_task_set_.erase(data.cmd);
            }
            else{
                std::string str_msg = JsonParse::ParseReplyCodeMessage(data.cmd, 101);
                mqtt_client_ptr_->Publish(PlatFormParam::GetInstance()->ReplyTopic(), str_msg);
                executing_task_set_.erase(data.cmd);
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

void TaskExecute::PubAllParamater()
{
    if(!service_manager_ptr_){
        std::cout << "service_manager_ptr_ is null" << std::endl;
        return;
    }
    auto param_service = service_manager_ptr_->GetService(PARAM_MANAGER_OBJ);
    if(!param_service){
        std::cout << "param_service is null" << std::endl;
        return;
    }

    std::list<ParamProtocol::ParamAnyType> param_lst;
    static_cast<ParamManager*>(param_service.get())->GetAllParam(param_lst);

    //解析
    PubParamater(param_lst);
}

void TaskExecute::PubChangedParamater(std::list<ParamProtocol::ParamAnyType>& param_lst)
{
    //解析
    PubParamater(param_lst);
}

void TaskExecute::PubParamater(std::list<ParamProtocol::ParamAnyType>& param_lst)
{
    nlohmann::json root_json;

    auto func = [&](auto&& arg) {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, ParamProtocol::ParamVolume>) {
            nlohmann::json node_json;
            node_json["volume"] = arg.data;
        } else {
            std::cout << "" << std::endl;
        }
    };

    for(auto& param : param_lst){
        std::visit(func, param);
    }
}

} // namespace Iot

} // namespace Aws