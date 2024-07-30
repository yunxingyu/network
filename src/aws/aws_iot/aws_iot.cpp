#include "aws_iot.h"
#include "iot_env.h"

AwsIot::AwsIot(IotEnv* env) : IotInterface(env)
{
    aws_mqtt_client_ptr_ = std::make_shared<AwsMqttClient>();
    aws_task_ptr_ = std::make_shared<AwsTask>();
}

AwsIot::~AwsIot() 
{
    stop_thread_ = true;
}

void AwsIot::OnInit()
{
    auto iot_ctrl_ = env_ptr_->GetIotCtrlMngPtr();
    aws_task_ptr_->OnInit(iot_ctrl_);
    // 获取参数
    AwsMqttConfigParam aws_mqtt_param;
    aws_mqtt_param.host_port = 8883;
    /*
    .....
    */

    if(!aws_mqtt_client_ptr_->OnInit(aws_mqtt_param))
    {
        std::cout << "aws mqtt init failed" << std::endl;
    }
}

void AwsIot::Start()
{
    if(aws_mqtt_client_ptr_){
        aws_mqtt_client_ptr_->Start();
    }
}

void AwsIot::Stop()
{
    if(aws_mqtt_client_ptr_){
        aws_mqtt_client_ptr_->Stop();
    }
}

void AwsIot::Reset()
{
    // http 获取域名：
    std::string host_url = "";
    /*
    .....
    */
    if(aws_mqtt_client_ptr_){
        aws_mqtt_client_ptr_->Reset(host_url);
    }
}

void AwsIot::SuberMessageCallBack(const std::string& topic, const std::string& payload)
{
    StruMqttMsg mqtt_msg;
    mqtt_msg.topic = topic;
    mqtt_msg.payload = payload;

    mqtt_msg_queue_.push_back(mqtt_msg);
}

void AwsIot::ConnectedCallBack(bool is_connected)
{

}

void AwsIot::TaskPro()
{
    while (!stop_thread_)
    {
        StruMqttMsg msg;
        if(mqtt_msg_queue_.pop_wait(msg,100)){
            auto fun = std::async([this, msg](){
                aws_task_ptr_->ExecuteTask(msg.topic, msg.payload);
            });
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}
