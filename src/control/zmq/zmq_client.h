#pragma once

#include <iostream>
#include <functional>

class IotControlManager;

class ZmqClient {

public:
    ZmqClient(IotControlManager* iot_control_manager_ptr);

    void OnInit();
    
    void RegisterCallback(int event_id, std::function<void(int, const std::string)> callback);

private:
    IotControlManager* iot_control_mng_ptr_;
};