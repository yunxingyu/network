#pragma once

#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>

#include "event_monitor.h"
#include "event_send.h"

class EventBusService
{
private:
    EventBusService();
public:
    ~EventBusService() {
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
     * @param time_out 
     * @return int32_t 
     */
    int32_t SendEvent(EV_ID event_id, const void *data, int32_t data_len, int time_out = 0);

    /**
     * @brief 发送event事件
     * @param event_id 
     * @param time_out 
     * @return int32_t 
     */
    int32_t SendEvent(EV_ID event_id, int time_out = 0);

private:
    /**
     * @brief 将发送事件与对应的成功或失败回复事件绑定
     * @param send_event_id 
     * @param success_event_ids 
     * @param fail_event_ids 
     */
    void RegisterEventResult(EV_ID send_event_id, std::vector<EV_ID> success_event_ids, std::vector<EV_ID> fail_event_ids);

private:
    std::map<EV_ID, EventSend> event_result_monitor_map_;  //even事件结果映射注册map
    std::shared_ptr<EventMonitor> event_monitor_ptr_    {nullptr};
};
