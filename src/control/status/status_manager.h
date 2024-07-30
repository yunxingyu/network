#pragma once

#include <iostream>
#include <thread>

class IotControlManager;

class StatusManager
{
private:
    /* data */
public:
    StatusManager(IotControlManager* iot_control_manager_ptr);
    ~StatusManager(){}

    void OnInit();

private:
    void ListenStatusThread();

private:
    IotControlManager* iot_control_mng_ptr_;
};
