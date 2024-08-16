#pragma once

/**
 * 1、将发送的event事件与接收的event事件进行绑定
 * 2、接收的event事件与成功或失败状态绑定
 */
#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <atomic>

#include "event_monitor.h"

enum class EventResultStatus
{
    IDLE,
    SUCCESS,
    FAIL
};

class EventSend
{
public:
    EventSend()
    {
        event_result_ = std::make_shared<std::atomic<EventResultStatus>>(EventResultStatus::IDLE);
    }

    void RegisterEventResult(std::shared_ptr<EventMonitor> event_monitor_ptr ,std::vector<EV_ID> success_event_ids, std::vector<EV_ID> fail_event_ids)
    {
        if(event_monitor_ptr == nullptr){
            return;
        }

        for(auto event_id : success_event_ids){
            event_monitor_ptr->register_result_callback(event_id, [&](){ *event_result_.get() = EventResultStatus::SUCCESS;});
        }

        for(auto event_id : fail_event_ids){
            event_monitor_ptr->register_result_callback(event_id, [&](){ *event_result_.get() = EventResultStatus::FAIL;});
        }
    }

    void ResetEventResult()
    {
        *event_result_.get() = EventResultStatus::IDLE;
    }

    EventResultStatus GetEventResult()
    {
        return *event_result_.get();
    }
private:
   std::shared_ptr<std::atomic<EventResultStatus>> event_result_     {nullptr};
};