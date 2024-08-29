#include "task_handle.h"
#include "event_service.h"
#include "ld_log.h"
#include "dev_data_status.h"
#include <nlohmann/json.hpp>

TaskHandle::TaskHandle()
{

}

TaskHandle::~TaskHandle()
{

}

void TaskHandle::OnInit()
{

}

int TaskHandle::exec_handle(LDCtrlCmd::MowTaskCtrl& data)
{
    int ret = -1; // 默认返回失败
    LDCtrlCmd::TaskCtrlCmd task_cmd = data.task_cmd; // 获取任务控制命令
    switch(task_cmd) 
    {
    case LDCtrlCmd::TaskCtrlCmd::MOW_REGULAR:
        if(data.task_data.mow_regular){
            ret = SendMowRegular(data.task_data.mow_regular.value());
        }
        break;
    case LDCtrlCmd::TaskCtrlCmd::START_GLOBAL_MOW_TASK:
        ret = StartCharge();
        break;
    case LDCtrlCmd::TaskCtrlCmd::START_AREA_MOW_TASK:
        ret = StartMowAreaTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::PAUSE_MOW_TASK:
        ret = StopCharge();
        break;
    case LDCtrlCmd::TaskCtrlCmd::CONTINUE_TASK:
        ret = StopCharge();
        break;
    case LDCtrlCmd::TaskCtrlCmd::REQ_ALL_PATH:
        // DevDataStatus::need_send_his_path = true; // 请求历史路径
        break;
    case LDCtrlCmd::TaskCtrlCmd::START_NAV_TASK:
        if(data.task_data.mow_point){
            ret = StartNavTask(data.task_data.mow_point.value());
        }
        break;
    case LDCtrlCmd::TaskCtrlCmd::START_CHARGE_TASK:
        ret = StartCharge();
        break;
    case LDCtrlCmd::TaskCtrlCmd::PAUSE_CHARGE_TASK:
        ret = StopCharge();
        break;
    default:
        LOGE("unknow task cmd");
        break;
    }
    return ret;
}

int TaskHandle::StartCharge()
{
    int ret = EventBusService::Instance()->SendEvent(EV_START_FIND_CHARGE_CMD);
    if(ret != 0){
        LOGE("send start_charge event failed");
        return -1;
    }
    return 0;
}

int TaskHandle::StopCharge()
{
    int ret = EventBusService::Instance()->SendEvent(EV_STOP_FIND_CHARGE_CMD);
    if(ret != 0){
        LOGE("send stop_charge event failed");
        return -1;
    }
    return 0;
}

int TaskHandle::StartMowTask()
{
    int ret = EventBusService::Instance()->SendEvent(EV_START_MOW_CMD);
    if(ret != 0){
        LOGE("send start_mow_task event failed");
        return -1;
    }
    return 0;
}

int TaskHandle::StartMowAreaTask()
{
    int ret = EventBusService::Instance()->SendEvent(EV_START_CUSTOM_AREA_MOW_CMD);
    if(ret != 0){
        LOGE("send start_mow_task event failed");
        return -1;
    }
    return 0;
}

int TaskHandle::StopMowTask()
{
    int ret = EventBusService::Instance()->SendEvent(EV_PAUSE_MOW_CMD);
    if(ret != 0){
        LOGE("send stop_mow_task event failed");
        return -1;
    }
    return 0;
}

int TaskHandle::StartNavTask(LDCtrlCmd::MowPoint& data)
{
    try{
        nlohmann::json json_data = data;
        std::string str_json_data = json_data.dump();
        int ret = EventBusService::Instance()->SendEvent(EV_START_GO_TARGET_POINT_CMD, str_json_data.c_str(), str_json_data.length());
        if(ret != 0){
            LOGE("send mow_point event failed");
            return -1; 
        }
    }
    catch(const nlohmann::json::parse_error& e){
        LOGE("mow_point json parse error:%s",e.what());
        return -1;
    }
    return 0;
}

int TaskHandle::SendMowRegular(LDCtrlCmd::MowRegular& data)
{
    try{
        nlohmann::json json_data = data;
        std::string str_json_data = json_data.dump();
        int ret = EventBusService::Instance()->SendEvent(EV_SET_TIMETACTICS, str_json_data.c_str(), str_json_data.length());
        if(ret != 0){
            LOGE("send mow_point event failed");
            return -1; 
        }
    }
    catch(const nlohmann::json::parse_error& e){
        LOGE("mow_point json parse error:%s",e.what());
        return -1;
    }
    return 0;
}