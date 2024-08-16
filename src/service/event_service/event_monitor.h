#pragma once

#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <nlohmann/json.hpp>

#include "event_bus.h"
#include "event_def.h"

class EventMonitor
{
public:
    EventMonitor();
    
    ~EventMonitor() {
        is_monitor_thread_running_ = false;
    }

    void OnInit();

    void StartMonitor();

    int32_t SendEvent(EV_ID event_id, const void *data, int32_t data_len);

    int32_t SendEvent(EV_ID event_id);

    void register_result_callback(EV_ID event_id, std::function<void()> callback);

private:
    void MonitorThread();

    void OnEventMsg(EvMsg& msg);
private:
    bool is_monitor_thread_running_ {true};
    std::map<EV_ID, std::function<void()>> event_result_callback_map_;

    std::shared_ptr<EventBus> event_bus_ptr_    {nullptr};
};