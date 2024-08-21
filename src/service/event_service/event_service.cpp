#include "event_data_define.h"
#include "event_service.h"
#include "service_manager.h"
#include "connect_status.h"
#include "dev_data_status.h"
#include "dev_model_status.h"
#include "appointment_info.h"
#include "ld_log.h"
#include "dev_shm.h"
#include "data_protocol.h"

EventBusService::EventBusService()
{
    //初始化事件列表
    int32_t size_1 = sizeof(iot_events_list) / sizeof(int16_t);
    int32_t size_2 = event_map.size();
    int32_t size_3 = error_map.size();

    int32_t len = size_1 + size_2 + size_3;
    EV_ID monitor_event_list[len];

    int pos = 0;
    for(int i = 0; i < size_1; i++){
        monitor_event_list[pos] = iot_events_list[i];
        pos++;
    }

    for(auto[key, value] : event_map){
        //注册事件
        monitor_event_list[pos] = key;
        pos++;
    }

    for(auto[key, value] : error_map){
        //注册事件
        monitor_event_list[pos] = key;
        pos++;
    }

    const EV_ID *sub_event_list = monitor_event_list;
    event_bus_ptr_ = std::make_shared<EventBus>(sub_event_list, len);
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
            auto it = event_map.find(msg.id);
            if (it != event_map.end()) {
                LOGD("EV_ID:%d(%s),from:%s, report event_code:%d to app", msg.id, GetEventStr(msg.id), msg.from, it->second);
                int event_code = it->second;
                DevDataStatus::event_code = event_code;
            }
            it = error_map.find(msg.id);
            if (it != error_map.end()) {
                LOGD("EV_ID:%d(%s),from:%s, report err_code:%d to app", msg.id, GetEventStr(msg.id), msg.from, it->second);
                int err_code = it->second;
                DevDataStatus::err_code = err_code;
            }
            OnEventMsg(msg);
        } else {
            LOGE("recv event msg incomplete,recv_len:%d,msg.id:%d,msg.from:%s,msg.data_len:%d", recv_len, msg.id, msg.from, msg.data_len);
        }
    }
}

void EventBusService::OnEventMsg(EvMsg& msg)
{
    auto event_id = msg.id;
    switch(event_id)
    {
    case EV_GPS_CONNECTED:
        ConnectedStatus::rtk_state = 1;
        break;
    case EV_GPS_DISCONNECTED:
        ConnectedStatus::rtk_state = 0;
        break;
    case EV_MS_UPDATA:
        ModUIBoardStatusFb mow_status;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_UI_BOARD_STATUS_FB, &mow_status);
        DevModelStatus::dev_model = (DevModelStatus::EU_DevModel)mow_status.MowerStatus;
        break;
    case EV_FIRMWARE_UPGRADE_DONE:
        DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::SUCCESS;
        DevModelStatus::change_ota_status();
        break;
    case EV_FIRMWARE_UPGRADE_FAIL:
        DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::FAILED;
        DevModelStatus::change_ota_status();
        break;
    case EV_SET_TIMETACTICS_CHANGE:
        AppointmentInfo::change_status();
        break;
    default:
        break;  
    }
}