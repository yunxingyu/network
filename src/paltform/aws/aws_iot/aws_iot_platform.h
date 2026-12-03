/**
 * @file aws_iot.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 
 * @version 0.1
 * @date 2024-08-01
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#pragma once

#include <memory>

#include "model_iot_network.h"
#include "mqtt_client.h"
#include "task_execute.h"

namespace Aws{

namespace Iot{

class AwsIotPlatFrom : public ModelIotNetwork
{
public:
    AwsIotPlatFrom();

    virtual ~AwsIotPlatFrom();

    virtual void OnInit() override;

    virtual void Start() override;

    virtual void Stop() override;

    virtual void Reset() override;

    virtual void PushData(const char *data, int len) override;

    virtual void PushServiceData(const char *data, int len) override;

    virtual bool IsConnected() override
    {
        if (aws_mqtt_client_ptr_ != nullptr) {
            return aws_mqtt_client_ptr_->IsConnected();
        }
        return false;
    }
    
    /**
     * @brief 设置连接首次消息标志
     * @param value true-设置为首次消息，false-清除首次消息标志
     * @note 在调用ReqIOTAllProps之前，需要将此标志设置为true，以便能够接收documents消息
     */
    void SetConnectFirstMsg(bool value) {
        if (aws_mqtt_client_ptr_ != nullptr) {
            aws_mqtt_client_ptr_->SetConnectFirstMsg(value);
        }
    }
private:
    void InitMqttClient();

private:
    std::shared_ptr<TaskExecute> task_execute_ptr_              {nullptr};
    std::shared_ptr<Net::MqttClient> aws_mqtt_client_ptr_         {nullptr};
};

} // namespace Iot
} // namespace Aws