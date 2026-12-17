#include "task_handle.h"
#include "event_service.h"
#include "ld_log.h"
#include "file_param_info.h"
#include "path_util.h"
#include "s3_protocol_define.h"
#include "date_time.h"
#include "time_uuid.h"
#include "connect_status.h"
#include "machine_info.h"
#include <nlohmann/json.hpp>
#include "platform_type.h"
#include "dev_model_status.h"
#include "remote_map_manager.h"
#include "shm_mod.h"

TaskHandle::TaskHandle() : upload_inf_ptr_(std::make_shared<CloudUploadInf>())
{
}

TaskHandle::~TaskHandle()
{
    stop_thread_ = true;
}

void TaskHandle::OnInit()
{
    //初始化检查报错
    ModgrassstateFb grass_state_fb;
    ShmMod shm_mod;
    shm_mod.GetModByID(MOD_ID_BOARD_COLLECT_STATE_FB, &grass_state_fb);
    ModBoardGrassErrType error_state = grass_state_fb.err;
    EventBus evb;
    if (error_state.state.deflector_hall_break == 1 && grass_state_fb.grass_box_check != 1) {
        LOGD(" TaskHandle::OnInit() SendEvent(EV_ERROR_DEFLECTOR_HALL_BREAK)");
        evb.SendEvent(EV_ERROR_DEFLECTOR_HALL_BREAK);
    }
    // 集草框损坏且档草板不再位，报错
    if (error_state.state.grassbag_hall_break == 1 && grass_state_fb.grass_deflector != 1) {
        LOGD(" CollectorBoardProcessor::ModErrorStateFbHandler SendEvent(EV_ERROR_GRASS_HALL_BREAK)");
        evb.SendEvent(EV_ERROR_GRASS_HALL_BREAK);
    }
}

int TaskHandle::exec_handle(LDCtrlCmd::ReqAllPath& data)
{
    LOGD("TaskHandle::exec_handle. ReqAllPath ... ");
    if(ConnectedStatus::wifi_state() != 1){
        LOGW("TaskHandle::exec_handle. wifi no connected ... ");
        return -1;
    }

    if(is_path_upload_thread_finish){
        is_path_upload_thread_finish = false;
        std::thread(&TaskHandle::ReqAllPath, this).detach();
    }
    else{
        LOGD("TaskHandle::exec_handle. is_path_upload_thread_finish false. ... ");
    }
    return 1;
}

int TaskHandle::exec_handle(LDCtrlCmd::StopAllTasks& data)
{
    LOGD("TaskHandle::exec_handle. StopAllTasks ... ");
    EventBusService::Instance()->SendEvent(EV_APP_STOP_ALL_TASKS_CMD);
    return 1;
}

int TaskHandle::exec_handle(LDCtrlCmd::MowTaskCtrl& data)
{
    int ret = -1; // 默认返回失败
    LDCtrlCmd::TaskCtrlCmd task_cmd = data.task_cmd; // 获取任务控制命令
    LOGD("TaskHandle::exec_handle task_cmd[%d]",task_cmd);
    switch(task_cmd) 
    {
    case LDCtrlCmd::TaskCtrlCmd::START_GLOBAL_MOW_TASK:
        ret = StartMowTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::START_AREA_MOW_TASK:
        if(data.task_data.mow_area_ids){
            ret = StartMowAreaTask(data.task_data.mow_area_ids.value());
        }
        break;
    case LDCtrlCmd::TaskCtrlCmd::PAUSE_MOW_TASK:
        ret = PauseMowTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::CONTINUE_TASK:
        ret = StartMowTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::STOP_AREA_MOW_TASK:
        ret = StopAreaMowTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::STOP_MOW_TASK:
        ret = StopMowTask();
        break;   
    case LDCtrlCmd::TaskCtrlCmd::REQ_ALL_PATH:
        if (is_path_upload_thread_finish) {
            is_path_upload_thread_finish = false;
            std::thread(&TaskHandle::ReqAllPath, this).detach();
        }
        ret = 1; // 成功=1：ret 原样作 state 上报云端（exec_handle(ReqAllPath&) 同样返回 1）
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
    case LDCtrlCmd::TaskCtrlCmd::STOP_NAV_POINT_TASK:
        ret =  1;
        EventBusService::Instance()->SendEvent(EV_STOP_GO_TARGET_POINT_CMD);
        break;
    case LDCtrlCmd::TaskCtrlCmd::START_RID_MOW_TASK:
        ret = StartMowRidTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::START_DUMP_GRASS_TASK:
        ret = StartDumpGrassTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::STOP_DUMP_GRASS_TASK:
        ret = StopDumpGrassTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::START_REGION_MOW:
        if(!data.task_data.mow_area_ids.value().empty()){
            ret = StartRegionMowTask(data.task_data.mow_area_ids.value());
        }
        break;
    case LDCtrlCmd::TaskCtrlCmd::STOP_REGION_MOW:
        ret = StopRegionMowTask();
        break;
    case LDCtrlCmd::TaskCtrlCmd::DELETE_SUB_MAP:
        if (data.task_data.delete_sub_map) {
            ret = DeleteSubMap(data.task_data.delete_sub_map.value());
        }
        break;
    default:
        LOGE("unknow task cmd:%d",(int)task_cmd);
        break;
    }
    return ret;
}

int TaskHandle::StartCharge()
{
    LOGD("===========StartCharge===========");
    EventBusService::Instance()->SendEvent(EV_START_FIND_CHARGE_CMD);
    return 1;
}

int TaskHandle::StopCharge()
{
    LOGD("===========StopCharge===========");
    EventBusService::Instance()->SendEvent(EV_STOP_FIND_CHARGE_CMD);
    return 1;
}

int TaskHandle::StartMowTask()
{
    LOGD("===========StartMowTask===========");
    EventBusService::Instance()->SendEvent(EV_START_MOW_CMD);
    return 1;
}

int TaskHandle::StartMowAreaTask(std::string& data)
{
    LOGD("=========== StartMowAreaTask =========== data[%s]",data.c_str());
    DevModelStatus::active_area = data;
    EventBusService::Instance()->SendEvent(EV_START_CUSTOM_AREA_MOW_CMD, data.c_str(), data.length());
    return 1;
}

int TaskHandle::PauseMowTask()
{
    LOGD("=========== PauseMowTask ===========");
    EventBusService::Instance()->SendEvent(EV_PAUSE_MOW_CMD);
    return 1;
}

int TaskHandle::StopMowTask()
{
    LOGD("=========== StopMowTask ===========");
    EventBusService::Instance()->SendEvent(EV_STOP_MOW_CMD);
    return 1;
}

int TaskHandle::StopAreaMowTask()
{
    LOGD("=========== StopAreaMowTask ===========");
    EventBusService::Instance()->SendEvent(EV_STOP_CUSTIOM_AREA_MOW_CMD);
    return 1;
}

int TaskHandle::StartNavTask(LDCtrlCmd::MowPoint& data)
{
    LOGD("===========StartNavTask===========");
    try {
        nlohmann::json json_data = data;
        std::string str_json_data = json_data.dump();
        EventBusService::Instance()->SendEvent(EV_START_GO_TARGET_POINT_CMD, str_json_data.c_str(), str_json_data.length());
        DevModelStatus::update_point_xy(data.x, data.y);
    } catch (const nlohmann::json::exception &e) {
        LOGE("mow_point json parse error:%s", e.what());
        return -1;
    }
    return 1;
}

int TaskHandle::StartRegionMowTask(std::string& data)
{
    LOGD("===========StartRegionMowTask===========");
    try {
        LOGD("EV_START_AUTO_ZONE_MOW_CMD str_json_data[%s]",data.c_str());
        EventBusService::Instance()->SendEvent(EV_START_AUTO_ZONE_MOW_CMD, data.c_str(), data.length());
        DevModelStatus::region_area = data;
    } catch (const nlohmann::json::exception &e) {
        LOGE("mow_point json parse error:%s", e.what());
        return -1;
    }
    return 1;
}

int TaskHandle::StopRegionMowTask(){
    LOGD("===========StopRegionMowTask==========="); 
    EventBusService::Instance()->SendEvent(EV_STOP_AUTO_ZONE_MOW_CMD);
    return 1;
}

int TaskHandle::StartMowRidTask() {
    LOGD("===========StartMowRidTask===========");
    EventBusService::Instance()->SendEvent(EV_START_BORDER_MOW_CMD);
    return 1;
}

int TaskHandle::SendMowRegular(std::string& data)
{
    EventBusService::Instance()->SendEvent(EV_SET_TIMETACTICS, data.c_str(), data.length());
    return 1;
}

int TaskHandle::StartDumpGrassTask()
{
    LOGD("===========StartDumpGrassTask===========");
    EventBusService::Instance()->SendEvent(EV_DUMP_GRASS_CMD);
    return 1;
}

int TaskHandle::StopDumpGrassTask()
{
    LOGD("===========StopDumpGrassTask===========");
    EventBusService::Instance()->SendEvent(EV_STOP_DUMP_GRASS_CMD);
    return 1;
}

int TaskHandle::DeleteSubMap(LDCtrlCmd::DeleteSubMap& data) {
    LOGD("===========DeleteSubMap===========");
    try {
        nlohmann::json json_data = data;
        std::string str_json_data = json_data.dump();
        EventBusService::Instance()->SendEvent(EV_APP_DELETE_SUB_REGION, str_json_data.c_str(), str_json_data.length());
    } catch (const nlohmann::json::exception &e) {
        LOGE("delete_sub_map json parse error:%s", e.what());
        return -1;
    }
    return 1;
}

void TaskHandle::ReqAllPath()
{
    LOGD("===========ReqAllPath===========");
    std::string str_path_data;
    MowPath mow_path;
    std::vector<char> buffer;

    if (!PathUtil::Instance()->GetHistoryPathData(mow_path))
    {
        LOGE("GetHistoryPathData failed!");
        is_path_upload_thread_finish = true;
        return;
    }

    std::string str_file_name = TimeUUID::generateUUID();
    LOGD("has get all path data:%s", str_file_name.c_str());

    std::string upload_path_param;
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_path_req; // 上传文件请求
        upload_path_req.category = "device";
        upload_path_req.sub_category = "path";
        upload_path_req.file_name = "path/path_" + MachineInfo::dev_sn + ".txt";
        upload_path_req.file_type = S3_FILE_TYPE_PATH;
        upload_path_req.auth_mode = S3Protocol::AUTH_MODE_STS;
        upload_path_param = nlohmann::json(upload_path_req).dump();
    }

    //最多尝试3次
    int try_count = 0;
    while (try_count < 3)
    {
        if(stop_thread_){
            break;
        }
        // if(UploadDataToCloud(upload_path_param, buffer.data(), buffer_len) != 0){}
        if(UploadDataToCloud(upload_path_param, std::string(IOT_PATH_FILE_DIR)) != 0){
            try_count ++;
        }else{
            FileParamInfo::HistoryPathInfo history_path = FileParamInfo::history_path_info();
            history_path.path_id = mow_path.path_id;
            history_path.map_id = FileParamInfo::cur_used_map_id();
            FileParamInfo::history_path_info = history_path;
            FileParamInfo::history_path_info_changed = 1;
            break;
        }

        if(stop_thread_){
            break;
        }
    }
    is_path_upload_thread_finish = true;
}

int TaskHandle::UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len)
{
    LOGD("TaskHandle::UploadDataToCloud Start %s", upload_param.c_str());

    if (upload_inf_ptr_->StartUpload(upload_param, data, len)) {
        LOGD("TaskHandle::UploadDataToCloud Success");
        return 0;
    } else {
        LOGE("TaskHandle::UploadDataToCloud Fail");
        return -1;
    }
}

int TaskHandle::UploadDataToCloud(const std::string& upload_param,const std::string& file_path)
{
    LOGD("TaskHandle::UploadDataToCloud Start %s,file_path[%s]", upload_param.c_str(),file_path.c_str());

    if (upload_inf_ptr_->StartUpload(upload_param, file_path)) {
        LOGD("TaskHandle::UploadDataToCloud Success");
        return 0;
    } else {
        LOGE("TaskHandle::UploadDataToCloud Fail");
        return -1;
    }
}