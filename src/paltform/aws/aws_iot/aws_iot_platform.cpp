#include "aws_iot_platform.h"
#include "platform_param.h"
#include "aws_iot_define.h"
#include "dev_param_info.h"
#include "machine_info.h"
#include "ld_log.h"
#include "ld_aws_push_data_define.h"
#include <file_utils.h>
namespace Aws{

namespace Iot{

AwsIotPlatFrom::AwsIotPlatFrom() : ModelIotNetwork()
{
    aws_mqtt_client_ptr_ = std::make_shared<Net::MqttClient>();
    task_execute_ptr_ = std::make_shared<TaskExecute>(aws_mqtt_client_ptr_);
}

AwsIotPlatFrom::~AwsIotPlatFrom() 
{

}

void AwsIotPlatFrom::OnInit() 
{    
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
        aws_mqtt_client_ptr_->Reset(MachineInfo::aws_iot_host());
    }
}

void AwsIotPlatFrom::InitMqttClient()
{
    Net::MqttConfigParam aws_mqtt_param;

    aws_mqtt_param.sn = MachineInfo::dev_sn;
    aws_mqtt_param.host = MachineInfo::aws_iot_host();
    aws_mqtt_param.host_port = MachineInfo::aws_iot_port();
    aws_mqtt_param.ca_file = MachineInfo::aws_ca_path();
    aws_mqtt_param.cert_file = MachineInfo::aws_cert_path();
    aws_mqtt_param.key_file = MachineInfo::aws_key_path();

    aws_mqtt_param.will_topic = PLATFORM_PARAM->WillTopic();
    aws_mqtt_param.will_payload = "{\"state\":{\"reported\":{\"online\":{\"value\":0,\"time\":0}}}}";

    std::vector<std::string> suber_topics;
    suber_topics.push_back(PLATFORM_PARAM->ServiceTopic());
    suber_topics.push_back(PLATFORM_PARAM->DocumentsTopic());
    aws_mqtt_param.suber_topics = suber_topics;

    if(!aws_mqtt_client_ptr_->OnInit(aws_mqtt_param))
    {
        LOGE("aws mqtt init failed");
    }
}

void AwsIotPlatFrom::PushData(const char *data, int len)
{
    try{
        std::string str_data = data;
        nlohmann::json root_json = nlohmann::json::parse(str_data);
        nlohmann::json send_json;
        send_json["state"]["reported"] = root_json;

        if(aws_mqtt_client_ptr_){
            if(aws_mqtt_client_ptr_->IsConnected()){
                auto ret = aws_mqtt_client_ptr_->Publish(PLATFORM_PARAM->ReplyTopic(), send_json.dump());
                LOGE("aws_mqtt_client_ptr_->Publish ret: %d", ret);
            }
            else
            {
                LOGE("aws mqtt client is not connected");
            }
        }
        else
        {
            LOGE("aws mqtt client is null");
        }
    }catch(nlohmann::json::exception& e){
        LOGE("parse service protocol error: %s", e.what());
    }
}

void AwsIotPlatFrom::PushServiceData(const char *data, int len)
{
    try{
        std::string str_data = data;
        nlohmann::json root_json = nlohmann::json::parse(str_data);
        nlohmann::json send_json;
        send_json["state"]["reported"] = root_json;

        if(aws_mqtt_client_ptr_){
            if(aws_mqtt_client_ptr_->IsConnected()){
                auto ret = aws_mqtt_client_ptr_->Publish(PLATFORM_PARAM->ServiceTopic(), send_json.dump());
                LOGI("PushServiceData Publish ret: %d, ServiceTopic:%s", ret, PLATFORM_PARAM->ServiceTopic().c_str());
            }
            else
            {
                LOGE("PushServiceData: aws mqtt client is not connected");
            }
        }
        else
        {
            LOGE("PushServiceData: aws mqtt client is null");
        }
    }catch(nlohmann::json::exception& e){
        LOGE("PushServiceData parse service protocol error: %s", e.what());
    }
}

}
}