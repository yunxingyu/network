#include "aws_iot_platform.h"
#include "iot_environment.h"
#include "platform_param.h"

namespace Aws{

namespace Iot{

AwsIotPlatFrom::AwsIotPlatFrom(IotEnvironment* env) : IotPlatformInf(env)
{
    aws_mqtt_client_ptr_ = std::make_shared<AwsMqttClient>();
    task_execute_ptr_ = std::make_shared<TaskExecute>(aws_mqtt_client_ptr_);
}

AwsIotPlatFrom::~AwsIotPlatFrom() 
{
}

void AwsIotPlatFrom::OnInit()
{
    auto service_mng = iot_env_ptr_->GetServiceManagerPtr();
    task_execute_ptr_->SetServiceManagerPtr(service_mng);

    AwsMqttConnectCallBack con_callback = [this](bool isConnected){
        task_execute_ptr_->ConnectedCallBack(isConnected);
    };

    AwsMqttMessageCallBack message_callback = [this](const std::string& topic, const std::string& message){
        task_execute_ptr_->ReceiveAwsMessage(topic, message);
    };

    aws_mqtt_client_ptr_->RegisterConnectionCallback(con_callback);
    aws_mqtt_client_ptr_->RegisterMessageCallback(message_callback);
    
    // 获取参数
    PlatFormParam::GetInstance()->OnInit();

    AwsMqttConfigParam aws_mqtt_param;
    aws_mqtt_param.sn = PlatFormParam::GetInstance()->Sn();
    aws_mqtt_param.host = PlatFormParam::GetInstance()->Host();
    aws_mqtt_param.host_port = 8883;
    aws_mqtt_param.ca_file = PlatFormParam::GetInstance()->CaPath();
    aws_mqtt_param.cert_file = PlatFormParam::GetInstance()->CertPath();
    aws_mqtt_param.key_file = PlatFormParam::GetInstance()->KeyPath();

    aws_mqtt_param.will_topic = "$aws/things/"+ aws_mqtt_param.sn +"/shadow/name/property/update";
    aws_mqtt_param.will_payload = "{\"state\":{\"reported\":{\"generation\": 2, \"iot_state\": 1}}}";

    std::string suber_topic1 = PlatFormParam::GetInstance()->ReplyTopic();
    std::string suber_topic2 = PlatFormParam::GetInstance()->PropertyTopic();
    std::string suber_topic3 = PlatFormParam::GetInstance()->ConfigTopic();

    std::vector<std::string> suber_topics;
    suber_topics.push_back(suber_topic1);
    suber_topics.push_back(suber_topic2);
    suber_topics.push_back(suber_topic3);
    aws_mqtt_param.suber_topics = suber_topics;

    if(!aws_mqtt_client_ptr_->OnInit(aws_mqtt_param))
    {
        std::cout << "aws mqtt init failed" << std::endl;
    }
}

void AwsIotPlatFrom::Start()
{
    if(aws_mqtt_client_ptr_){
        aws_mqtt_client_ptr_->Start();
    }
}

void AwsIotPlatFrom::Stop()
{
    if(aws_mqtt_client_ptr_){
        aws_mqtt_client_ptr_->Stop();
    }
}

void AwsIotPlatFrom::Reset()
{
    // http 获取域名：
    std::string user_id = "";
    PlatFormParam::GetInstance()->RequestAwsHost(user_id);
    /*
    .....
    */
    if(aws_mqtt_client_ptr_){
        aws_mqtt_client_ptr_->Reset(PlatFormParam::GetInstance()->Host());
    }
}

void AwsIotPlatFrom::PubDevData(const std::string& data)
{

}

}
}