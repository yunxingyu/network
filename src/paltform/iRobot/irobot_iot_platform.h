/**
 * @file aws_iot.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 
 * @version 0.1
 * @date 2024-08-01
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#pragma once

#include <memory>
#include <string>
#include <functional>

#include "model_iot_network.h"
#include "irobot_ipc_wrapper.h"
#include "irobot_task_execute.h"

namespace iRobot{

namespace Iot{

class iRobotIotPlatFrom : public ModelIotNetwork
{
public:
    iRobotIotPlatFrom();

    virtual ~iRobotIotPlatFrom();

    virtual void OnInit() override;

    virtual void Start() override;

    virtual void Stop() override;

    virtual void Reset() override;

    virtual void PushData(const char *data, int len) override;

    virtual bool IsConnected() override;

private:
    void InitIpcClient();

private:
    std::shared_ptr<LDSpace::iRobotIPCWrapper> ipc_wrapper_;
    std::shared_ptr<iRobotTaskExecute> task_execute_;
};

} // namespace Iot
} // namespace iRobot