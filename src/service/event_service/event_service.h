#pragma once

#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>

#include "event_bus.h"
#include "event_def.h"
class EventBusService
{
private:
    EventBusService();
public:
    ~EventBusService() {
        is_monitor_thread_running_ = true;
    }

    static EventBusService* Instance()
    {
        static EventBusService instance;
        return &instance;
    }

    void OnInit();

    /**
     * @brief 开启event_bus监听
     */
    void StartMonitor();

    /**
     * @brief 发送event事件
     * @param event_id 
     * @param data 
     * @param data_len 
     * @return int32_t 
     */
    int32_t SendEvent(EV_ID event_id, const void *data, int32_t data_len);

    /**
     * @brief 发送event事件
     * @param event_id 
     * @return int32_t 
     */
    int32_t SendEvent(EV_ID event_id);

private:
    void MonitorThread();

    void OnEventMsg(EvMsg& msg);

private:
    bool is_monitor_thread_running_ {true};

    std::shared_ptr<EventBus> event_bus_ptr_    {nullptr};
};
