#include "event_data_define.h"
#include "event_service.h"
#include "service_manager.h"

EventBusService::EventBusService()
{
    event_bus_ptr_ = std::make_shared<EventBus>(iot_events_list, sizeof(iot_events_list) / sizeof(int16_t));
}
    
void EventBusService::OnInit()
{

}

void EventBusService::StartMonitor()
{
    std::thread(&EventBusService::MonitorThread, this).detach();
}

int32_t EventBusService::SendEvent(EV_ID event_id, const void *data, int32_t data_len)
{
    if(event_bus_ptr_){
        event_bus_ptr_->SendEvent(event_id, data, data_len);
    }
    return -1;
}

int32_t EventBusService::SendEvent(EV_ID event_id)
{
    if(event_bus_ptr_){
        event_bus_ptr_->SendEvent(event_id);
    }
    return -1;
}

void EventBusService::MonitorThread()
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

void EventBusService::OnEventMsg(EvMsg& msg)
{
    
}