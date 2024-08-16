#include "event_service.h"

EventBusService::EventBusService() 
{
    event_monitor_ptr_ = std::make_shared<EventMonitor>();
}

void EventBusService::OnInit()
{

}

void EventBusService::StartMonitor()
{

}

int32_t EventBusService::SendEvent(EV_ID event_id, const void *data, int32_t data_len, int time_out)
{
    if(time_out == 0){
        return event_monitor_ptr_->SendEvent(event_id, data, data_len);
    }

    auto itor = event_result_monitor_map_.find(event_id);
    if(itor == event_result_monitor_map_.end())
    {
        return event_monitor_ptr_->SendEvent(event_id, data, data_len);
    }

    itor->second.ResetEventResult();
    int iRet = event_monitor_ptr_->SendEvent(event_id, data, data_len);
    if(iRet != 0){
        return iRet;
    }

    int cnt  = 0;
    while(true){
        if(itor->second.GetEventResult() == EventResultStatus::SUCCESS){
            return 0;
        }
        if(cnt *100 > time_out){
            return -1;
        }
        cnt ++;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    return -1;
}

int32_t EventBusService::SendEvent(EV_ID event_id, int time_out)
{
    if(time_out == 0){
        return event_monitor_ptr_->SendEvent(event_id);
    }
    return -1;
}

void EventBusService::RegisterEventResult(EV_ID send_event_id, std::vector<EV_ID> success_event_ids, std::vector<EV_ID> fail_event_ids)
{
    if(event_monitor_ptr_ == nullptr){
        return;
    }

    auto itor = event_result_monitor_map_.find(send_event_id);
    if(itor != event_result_monitor_map_.end()){
        return;
    }

    EventSend event_send;
    event_send.RegisterEventResult(event_monitor_ptr_, success_event_ids, fail_event_ids);
    event_result_monitor_map_.emplace(send_event_id,  event_send);
}
    