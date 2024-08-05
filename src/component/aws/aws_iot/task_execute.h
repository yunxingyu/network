#pragma once

#include <iostream>
#include <map>
#include <set>
#include <functional>
#include <memory>
#include "service_manager.h"
#include "block_queue.h"
#include "mqtt_client.h"
#include "service_handle.h"

namespace Aws{

namespace Iot{

struct ServiceData {
    std::string cmd;
    std::string msg;
};

class TaskExecute {

public:
    TaskExecute(std::shared_ptr<AwsMqttClient> mqtt_client_ptr);
    ~TaskExecute();

    void SetServiceManagerPtr(std::shared_ptr<ServiceManager> service_manager_ptr)
    {
        service_manager_ptr_ = service_manager_ptr;
    }

    std::shared_ptr<ServiceManager> GetServiceManagerPtr()
    {
        return service_manager_ptr_;
    }

    std::shared_ptr<ServiceManager> SetServiceManagerPtr()
    {
        return service_manager_ptr_;
    }

    void ReceiveAwsMessage(const std::string& topic, const std::string& msg);

    void ConnectedCallBack(bool connected);

private:
    void HandleThread();

private:
    bool is_stop_thread_    {false};
    BlockQueue<ServiceData,100> message_queue_;
    
    std::set<std::string> executing_task_set_;
    std::map<const::std::string, std::function<int(const std::string& msg)>> hand_map_;

    std::shared_ptr<ServiceManager> service_manager_ptr_         {nullptr};
    std::shared_ptr<AwsMqttClient> mqtt_client_ptr_              {nullptr};
};

} // namespace Iot
} // namespace Aws