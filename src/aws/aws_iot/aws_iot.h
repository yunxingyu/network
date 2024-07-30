#pragma once

#include "iot_interface.h"
#include "aws_mqtt_client.h"
#include "block_queue.h"
#include "aws_task.h"
#include <memory>

struct StruMqttMsg
{
    std::string topic;
    std::string payload;
};

class AwsIot : public IotInterface
{
public:
    AwsIot(IotEnv* env);

    virtual ~AwsIot();

    virtual void OnInit() override;

    virtual void Start() override;

    virtual void Stop() override;

    virtual void Reset() override;

    virtual void PubDevData(PubDevDataType data_type, const std::string& data) override
    {
        
    }

private:
    void SuberMessageCallBack(const std::string& topic, const std::string& payload);

    void ConnectedCallBack(bool connected);

    void TaskPro();

private:
    bool stop_thread_   {false};

    BlockQueue<StruMqttMsg, 100> mqtt_msg_queue_;
    std::shared_ptr<AwsTask> aws_task_ptr_              {nullptr};
    std::shared_ptr<AwsMqttClient> aws_mqtt_client_ptr_ {nullptr};
};