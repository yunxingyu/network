#include "event_monitor.h"
#include "event_data_define.h"
#include "service_manager.h"

EventMonitor::EventMonitor()
{
    event_bus_ptr_ = std::make_shared<EventBus>(iot_events_list, sizeof(iot_events_list) / sizeof(int16_t));
}
    
void EventMonitor::OnInit()
{

}

void EventMonitor::StartMonitor()
{
    std::thread(&EventMonitor::MonitorThread, this).detach();
}

int32_t EventMonitor::SendEvent(EV_ID event_id, const void *data, int32_t data_len)
{
    if(event_bus_ptr_){
        event_bus_ptr_->SendEvent(event_id, data, data_len);
    }
    return -1;
}

int32_t EventMonitor::SendEvent(EV_ID event_id)
{
    if(event_bus_ptr_){
        event_bus_ptr_->SendEvent(event_id);
    }
    return -1;
}

void EventMonitor::register_result_callback(EV_ID event_id, std::function<void()> callback)
{
    event_result_callback_map_.insert(std::make_pair(event_id, callback));
}

void EventMonitor::MonitorThread()
{
    if(event_bus_ptr_ == nullptr){
        return;
    }
    char event_buffer[128];
    while(is_monitor_thread_running_){
        int32_t recv_len = event_bus_ptr_->WaitEvent(event_buffer, sizeof(event_buffer), 100);
        if(recv_len <= 0){
            continue;
        }

        EvMsg msg(event_buffer, recv_len);
        if (msg.valid) {

            OnEventMsg(msg);
        } else {

        }
    }
}

void EventMonitor::OnEventMsg(EvMsg& msg)
{
    auto event_id = msg.id;
    auto itor = event_result_callback_map_.find(event_id);
    if(itor != event_result_callback_map_.end()){
        itor->second();
    }
}