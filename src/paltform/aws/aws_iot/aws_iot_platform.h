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

    virtual bool IsConnected() override
    {
        if (aws_mqtt_client_ptr_ != nullptr) {
            return aws_mqtt_client_ptr_->IsConnected();
        }
        return false;
    }
private:
    void InitMqttClient();

private:
    std::shared_ptr<TaskExecute> task_execute_ptr_              {nullptr};
    std::shared_ptr<Net::MqttClient> aws_mqtt_client_ptr_         {nullptr};
};

} // namespace Iot
} // namespace Aws