#pragma once

/**
 * @file distribution_network.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备配网服务
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include "service_base.h"
#include "service_protocol.h"

class DistributionNetwork : public ServiceBase
{
private:
    /* data */
public:
    DistributionNetwork(std::string name, ServiceManager *service_manager_ptr) : ServiceBase(name, service_manager_ptr) {}
    ~DistributionNetwork() {}

    virtual void OnInit() override;

    int exec_handle(ServiceProtocol::DistributionNet data);
};
