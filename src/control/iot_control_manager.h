#pragma once

#include <iostream>
#include <memory>
#include "iot_control_defined.h"
#include "zmq_client.h"
#include "iot_interface.h"
#include "status_manager.h"

class IotEnv;

class IotControlManager
{
public:
    IotControlManager(IotEnv* env);
    ~IotControlManager() {}

    void OnInit();

    std::shared_ptr<ZmqClient> GetZmqClientPtr() { 
        return zmq_client_ptr_; 
    }

    std::shared_ptr<StatusManager> GetStatusMngPtr() { 
        return status_mng_ptr_; 
    }

    std::shared_ptr<IotInterface> GetIotClientPtr();

public:
    void process_cmd(VolumeCtrlData data);

private:
    IotEnv* env_ptr  {nullptr};
    std::shared_ptr<ZmqClient> zmq_client_ptr_   {nullptr};
    std::shared_ptr<StatusManager> status_mng_ptr_   {nullptr};
};
