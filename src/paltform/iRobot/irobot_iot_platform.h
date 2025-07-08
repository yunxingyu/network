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
#include "iRobotIPCWrapper.h"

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

    virtual bool IsConnected() override
    {
        return false;
    }
private:

    int my_pdata_callback_ex(const char *json_str);

    LDSpace::iRobotIPCWrapper m_ipc;
};

} // namespace Iot
} // namespace iRobot