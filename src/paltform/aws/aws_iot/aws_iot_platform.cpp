#include "aws_iot_platform.h"
#include "iot_environment.h"
#include "platform_param.h"
#include "aws_iot_define.h"
#include "dev_param_info.h"
#include <file_utils.h>
namespace Aws{

namespace Iot{

AwsIotPlatFrom::AwsIotPlatFrom(IotEnvironment* env) : IotPlatformInf(env)
{
    aws_mqtt_client_ptr_ = std::make_shared<Net::MqttClient>();
}

AwsIotPlatFrom::~AwsIotPlatFrom() 
{

}

void AwsIotPlatFrom::OnInit() 
{
    auto service_mng = iot_env_ptr_->GetServiceManagerPtr();
    task_execute_ptr_ = std::make_shared<TaskExecute>(aws_mqtt_client_ptr_, service_mng);
    
    // 获取参数
    PlatFormParam::GetInstance()->OnInit();
    InitMqttClient();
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
    if(aws_mqtt_client_ptr_){
        aws_mqtt_client_ptr_->Reset(DevParamInfo::aws_iot_host());
    }
}

void AwsIotPlatFrom::InitMqttClient()
{
    Net::MqttConfigParam aws_mqtt_param;

    aws_mqtt_param.sn = DevParamInfo::dev_sn;
    aws_mqtt_param.host = DevParamInfo::aws_iot_host();
    aws_mqtt_param.host_port = DevParamInfo::aws_iot_port();
    aws_mqtt_param.ca_file = DevParamInfo::aws_ca_path();
    aws_mqtt_param.cert_file = DevParamInfo::aws_cert_path();
    aws_mqtt_param.key_file = DevParamInfo::aws_key_path();

    aws_mqtt_param.will_topic = PLATFORM_PARAM->WillTopic();
    aws_mqtt_param.will_payload = "{\"state\":{\"reported\":{\"generation\": 2, \"iot_state\": 1}}}";

    std::vector<std::string> suber_topics;
    suber_topics.push_back(PLATFORM_PARAM->ServiceTopic());
    aws_mqtt_param.suber_topics = suber_topics;

    if(!aws_mqtt_client_ptr_->OnInit(aws_mqtt_param))
    {
        std::cout << "aws mqtt init failed" << std::endl;
    }
}

}
}