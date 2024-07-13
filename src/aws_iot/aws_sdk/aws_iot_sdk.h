#pragma once

#include "aws_mqtt_client.h"
#include "ld_log.h"
#include "file_utils.h"

#include <thread>
#include <mutex>
#include <condition_variable>

struct MqttMsg
{
    std::string topic;
    std::string msg;
};

/// @brief mqtt 消息缓存区
/// @tparam max_size 

template <int max_size>
class MqttMsgBlockQueue
{
public:
MqttMsgBlockQueue(){}

bool push_back(MqttMsg stu_mqtt_msg)
{
    std::lock_guard<std::mutex> lock(mutex_);

    if(queue_.size() > max_size){
        return false;
    }

    queue_.push_back(stu_mqtt_msg);
    return true;
}

bool pop_wait(MqttMsg& stu_mqtt_msg, int ms)
{
    std::lock_guard<std::mutex> lock(mutex_);

    if(queue_.empty()) {
        
        if(not_empty_.wait_for(mutex_, std::chrono::milliseconds(ms)) == std::cv_status::timeout) {
            return false;
        }

        if(queue_.empty()){
            return false;
        }
    }

    stu_mqtt_msg = queue_.front();
    queue_.pop_front();
    return true;
}

bool full(){
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size() == max_size ? true : false;
}

bool empty(){
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.empty();
}

void clean()
{
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.clear();
}

private:
    mutable std::mutex mutex_;
    mutable std::condition_variable_any not_empty_;
    mutable std::list<MqttMsg> queue_;
};


class AwsIotSdk
{
private:
    /* data */
public:
    explicit AwsIotSdk(const std::string host_curl, const std::string& sn)
    {
        Aws::Crt::String root_path =  Aws::Crt::String(FileUtils::GetCurAppPath());
        AwsMqttConfigParm mqtt_config;
        mqtt_config.ca_path     = root_path +"certs/aws_mqtt.ca";
        mqtt_config.cert_path   = root_path +"certs/aws_mqtt.cert";
        mqtt_config.key_path    = root_path +"certs/aws_mqtt.key";
        mqtt_config.host_curl   = Aws::Crt::String(host_curl);
        mqtt_config.host_port   = 8883;
        mqtt_config.sn          = Aws::Crt::String(sn);

        std::vector<Aws::Crt::String> sub_topic_lst;
        sub_topic_lst.push_back("$aws/things/" + mqtt_config.sn + "/shadow/name/service/update");

        aws_mqtt_client_ = std::make_shared<AwsMqttClient>(mqtt_config, sub_topic_lst);

        connectCallbackFun con_callback = [&](bool is_connected){
            is_connected_ = is_connected;
        };

        suberCallbackFun sub_callback = [&](const std::string& topic, const std::string& message){
            suberMsgCallBack(topic, message);
        };

        aws_mqtt_client_->RegisterConnectCallBack(con_callback);
        aws_mqtt_client_->RegisterSuberCallBack(sub_callback);

        std::thread(&AwsIotSdk::taskPro, this).detach();
    }

    ~AwsIotSdk(){
        is_stoped_task_ = true;
    }

    void StartReconnected(){
        aws_mqtt_client_->StartReconneted();
    }

    void StartMqtt(){
        aws_mqtt_client_->Start();
    }

    void StopMqtt()
    {
        mqtt_msg_blockqueue_.clean();
        aws_mqtt_client_->Stop();
    }

    bool isConnected()
    {
        return is_connected_;
    }

    bool Publish(const std::string& topic, const std::string& msg){
        LOGE("Publish topic %s", topic.c_str());
        if(aws_mqtt_client_){
            return aws_mqtt_client_->Publish(topic, msg);
        }
        return false;
    }

    void RegisterSubMsgCallBack(suberCallbackFun& suber_response_cb) {
        suber_response_cb_ = std::move(suber_response_cb);
    }

private:
    void suberMsgCallBack(const std::string& topic, const std::string& msg){
        MqttMsg mqttmsg = {topic, msg};
        mqtt_msg_blockqueue_.push_back(mqttmsg);
    }

    void taskPro()
    {
        while (!is_stoped_task_)
        {
            MqttMsg msg;
            if(mqtt_msg_blockqueue_.pop_wait(msg,100)){
                std::future<void> sub_fu = std::async([this, msg](){
                    if(suber_response_cb_){
                        suber_response_cb_(msg.topic, msg.msg);
                    }
                });
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }

private:
    std::shared_ptr<AwsMqttClient> aws_mqtt_client_ {nullptr};

    bool is_connected_      {false};
    bool is_stoped_task_    {false};
    suberCallbackFun suber_response_cb_;
    MqttMsgBlockQueue<500> mqtt_msg_blockqueue_;
};
