#include "task_handle.h"
#include "event_service.h"
#include "ld_log.h"
#include "dev_data_status.h"
#include "file_param_info.h"
#include "path_util.h"
#include "cloud_upload_inf.h"
#include "s3_protocol_define.h"
#include "date_time.h"
#include <nlohmann/json.hpp>

TaskHandle::TaskHandle()
{

}

TaskHandle::~TaskHandle()
{
    stop_thread_ = true;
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
        ret = StartMowTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::START_AREA_MOW_TASK:
        ret = StartMowAreaTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::PAUSE_MOW_TASK:
        ret = StopMowTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::CONTINUE_TASK:
        ret = StopMowTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::REQ_ALL_PATH:
        if(is_path_upload_thread_finish){
            is_path_upload_thread_finish = false;
            std::thread(&TaskHandle::ReqAllPath, this).detach();
        }
        ret = 0;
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
    LOGD("===========StartCharge===========");
    EventBusService::Instance()->SendEvent(EV_START_FIND_CHARGE_CMD);
    return 0;
}

int TaskHandle::StopCharge()
{
    LOGD("===========StopCharge===========");
    EventBusService::Instance()->SendEvent(EV_STOP_FIND_CHARGE_CMD);
    return 0;
}

int TaskHandle::StartMowTask()
{
    LOGD("===========StartMowTask===========");
    EventBusService::Instance()->SendEvent(EV_START_MOW_CMD);
    return 0;
}

int TaskHandle::StartMowAreaTask()
{
    LOGD("===========StartMowAreaTask===========");
    EventBusService::Instance()->SendEvent(EV_START_CUSTOM_AREA_MOW_CMD);
    return 0;
}

int TaskHandle::StopMowTask()
{
    LOGD("===========StopMowTask===========");
    EventBusService::Instance()->SendEvent(EV_PAUSE_MOW_CMD);
    return 0;
}

int TaskHandle::StartNavTask(LDCtrlCmd::MowPoint& data)
{
    LOGD("===========StartNavTask===========");
    try{
        nlohmann::json json_data = data;
        std::string str_json_data = json_data.dump();
        EventBusService::Instance()->SendEvent(EV_START_GO_TARGET_POINT_CMD, str_json_data.c_str(), str_json_data.length());
    }
    catch(const nlohmann::json::parse_error& e){
        LOGE("mow_point json parse error:%s",e.what());
        return -1;
    }
    return 0;
}

int TaskHandle::SendMowRegular(std::string& data)
{
    LOGD("===========SendMowRegular===========");
    EventBusService::Instance()->SendEvent(EV_SET_TIMETACTICS, data.c_str(), data.length());
    return 0;
}

void TaskHandle::ReqAllPath()
{
    LOGD("===========ReqAllPath===========");
    std::shared_ptr<CloudUploadInf> upload_inf_ptr = std::make_shared<CloudUploadInf>();
    std::string str_path_data;

    MowPath mow_path;
    uint32_t start_pos = 0;
    if(PathUtil::Instance()->GetPathData(0, mow_path, start_pos, false)){
        PathUtil::Instance()->ParsePathData(mow_path, 0, str_path_data);
    }else{
        LOGE("GetPathData failed");
        is_path_upload_thread_finish = true;
        return;
    }

    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    char str_file_name[128] = {0};
    snprintf(str_file_name, sizeof(str_file_name), "%02d%02d%02d_%02d%02d%02d_path.txt",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    
    LOGD("has get all path data:%s", str_file_name);

    std::string upload_path_param;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_path_req; // 上传文件请求
    upload_path_req.category = "device";
    upload_path_req.sub_category = "path";
    upload_path_req.file_name = str_file_name;
    upload_path_param = nlohmann::json(upload_path_req).dump();
#endif

    //最多尝试3次
    bool upload_result = false; // 上传结果
    int try_count = 0;
    while (try_count < 3)
    {
        if(stop_thread_){
            upload_inf_ptr->StopUpload();
            break;
        }
        /* code */
        if(upload_inf_ptr->IsUploadFinished(upload_result))
        {
            if(upload_result){
                is_path_upload_thread_finish = true;

                uint64_t now = GetSystemTick();
                tm *t = GetSystemLocalTime(now);
                char path_file_name[128] = {0};
                snprintf(path_file_name, sizeof(path_file_name), "%02d%02d%02d%02d%02d%02d",
                            t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    

                FileParamInfo::path_time = path_file_name;
                LOGD("upload success, path_time %s", FileParamInfo::path_time().c_str());
                break;
            }else{
                try_count ++;
                if(try_count >=3){
                    is_path_upload_thread_finish = true;
                    LOGD("upload path failed, try_count: %d", try_count);
                }
            }
        }
        
        LOGD("start upload path");
        upload_inf_ptr->StartUpload(upload_path_param, str_path_data.c_str(), str_path_data.length());
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    is_path_upload_thread_finish = true;
}