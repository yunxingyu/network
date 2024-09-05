
#include "map_handle.h"
#include "event_service.h"
#include "ld_log.h"
#include "file_utils.h"
#include "dev_data_status.h"
#include "connect_status.h"
#include "path_util.h"
#include "date_time.h"
#include "model_manager.h"
#include <nlohmann/json.hpp>
#include <future>

#define AREA_SETTING       "/tmp/run/config/area_setting.json" //区域设置的文件
#define REMOTE_FORBID_AREA  "/tmp/run/config/remote_forbid_area.json" // 遥控禁区设置的文件

MapHandle::MapHandle()
{

}

MapHandle::~MapHandle()
{
    
}

void MapHandle::OnInit()
{

}

int MapHandle::exec_handle(LDCtrlCmd::MappingCtrl& data)
{
    LDCtrlCmd::MappingCtrlCmd ctrl_cmd = data.ctrl_cmd;
    switch (ctrl_cmd)
    {
    case LDCtrlCmd::MappingCtrlCmd::START:
        StartMapping(data);
        break;
    case LDCtrlCmd::MappingCtrlCmd::SWITCH:
        SwitchMapping(data);
        break;
    case LDCtrlCmd::MappingCtrlCmd::STOP:
        StopMapping(data);
        break;
    case LDCtrlCmd::MappingCtrlCmd::GET_ALL_PATH:
        return GetAllPath(data);
        break;
    }
    return -1;
}

int MapHandle::exec_handle(LDCtrlCmd::AreaSetCtrl data)
{
    LOGD("MapHandle::AreaSetCtrl=========");
    std::string str_area_info;
    if(data.area_info.forbid_areas.size() == 0){
        LOGE("area_set data is empty");
        return -1;
    }

    try{
        nlohmann::json json_data = data.area_info;
        str_area_info = json_data.dump();
    }
    catch(const nlohmann::json::parse_error& e){
        LOGE("area_set json parse error:%s",e.what());
        return -1;
    }

    if (FileUtils::FileExist(AREA_SETTING) == true) {
        if (FileUtils::RemoveFile(AREA_SETTING) == false) {
            LOGE("remove %s fail", AREA_SETTING);
            return 0;
        }
    }
    if (FileUtils::CreateEmptyFile(AREA_SETTING) == false) {
        LOGE("create %s fail", AREA_SETTING);
        return 0;
    }

    int len = str_area_info.length();
    if (FileUtils::WriteBinaryFile(AREA_SETTING, str_area_info.c_str(), len) == len) {
        LOGI("save area success");
        DevDataStatus::need_send_area = true;
        EventBusService::Instance()->SendEvent(EV_ACTIVE_FORBID_AREA);
    }
    return 0;
}

int MapHandle::exec_handle(LDCtrlCmd::DeleteMap data)
{
    LOGD("MapHandle::DeleteMap=========");
    EventBusService::Instance()->SendEvent(EV_DELETE_MAP);
    return 0;
}

void MapHandle::delete_map_info()
{
    std::string area_info_json = "{\"custom_areas\":[],\"forbid_areas\":[]}";
    
    if (FileUtils::FileExist(AREA_SETTING) == true) {
        FileUtils::RemoveFile(AREA_SETTING);
    }
    FileUtils::CreateEmptyFile(AREA_SETTING);
    FileUtils::WriteBinaryFile(AREA_SETTING, area_info_json.c_str(), area_info_json.length());

    if (FileUtils::FileExist(REMOTE_FORBID_AREA) == true) {
        FileUtils::RemoveFile(REMOTE_FORBID_AREA);
    }
    FileUtils::CreateEmptyFile(REMOTE_FORBID_AREA);
    std::string remote_area_info_json = "{\"forbid_areas\":[]}";
    FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, remote_area_info_json.c_str(),remote_area_info_json.length());

    DevDataStatus::need_send_area = true;
    DevDataStatus::map_time = 0, DevDataStatus::path_time = 0, DevDataStatus::forbid_time = 0;
}

void MapHandle::StartUploadMappingPathThread()
{
    LOGD("MapHandle::StartUploadMappingPathThread=========");
    std::lock_guard<std::mutex> lock(map_mutex_);
    if(is_thread_finish){
        stop_thread = false;
        is_thread_finish = false;
        std::thread(&MapHandle::UploadMappingPath, this).detach();
    }
}

void MapHandle::StopUploadMappingPathThread()
{
    LOGD("MapHandle::StopUploadMappingPathThread=========");
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread = true;
}

void MapHandle::SendMappingPathClosed(uint8_t data)
{
    LOGD("MapHandle::SendMappingPathClosed=========");
    auto ble_obj = ModelManager::Instance()->BleModel();
    if(ble_obj){            
        ble_obj->PubData((uint8_t)0x12, (char*)(&data), 1);
    }
}

int MapHandle::StartMapping(LDCtrlCmd::MappingCtrl& data)
{
    LOGD("MapHandle::StartMapping=========");
    if(data.mapping_type == LDCtrlCmd::MappingType::ACC){
        LOGD("MapHandle::StartMapping=======ACC==");
        EventBusService::Instance()->SendEvent(EV_APP_START_ACC_MAP);
    }
    else if(data.mapping_type == LDCtrlCmd::MappingType::REMOTE){
        LOGD("MapHandle::StartMapping=======REMOTE==");
        EventBusService::Instance()->SendEvent(EV_START_REMOTE_CTRL_BUILD_MAP);
    }
    else if(data.mapping_type == LDCtrlCmd::MappingType::REMOTE_AREA){
        LOGD("MapHandle::StartMapping=======REMOTE_AREA==");
        EventBusService::Instance()->SendEvent(EV_START_BUILD_FORBID_CMD);
    }else{
        LOGE("unknown mapping type");
        return -1;
    }

    // StartUploadMappingPathThread();
    return 0;
}

int MapHandle::StopMapping(LDCtrlCmd::MappingCtrl& data)
{
    LOGD("MapHandle::StopMapping=========");
    EventBusService::Instance()->SendEvent(EV_STOP_REMOTE_CTRL_BUILD_MAP);
    if(data.stop_type == LDCtrlCmd::MappingStopType::STOP_AND_CHARGE){
        EventBusService::Instance()->SendEvent(EV_START_FIND_CHARGE_CMD);
    }
    StopUploadMappingPathThread();
    return 0;
}

int MapHandle::SwitchMapping(LDCtrlCmd::MappingCtrl& data)
{
    LOGD("MapHandle::SwitchMapping=========");
    // 暂不支持
    LOGE("switch mapping");
    return 0;
}

int MapHandle::GetAllPath(LDCtrlCmd::MappingCtrl& data)
{
    LOGD("MapHandle::GetAllPath=========");
    is_upload_all_path = true;
    return 0;
}


void MapHandle::UploadMappingPath()
{
    LOGD("MapHandle::UploadMappingPath() =========");
    uint64_t last_send_path_time = GetCurrentTickMs();

    static uint32_t cur_real_path_pos = 0;

    while(!stop_thread)
    {   
        if(is_upload_all_path){
            uint32_t pos = 0;
            while(!stop_thread){
                MowPath buff = {};
                uint32_t cur_send_pos = pos;
                if(!PathUtil::Instance()->GetPathData(12, buff, pos, false)){
                    if(buff.path_len == 0){
                        is_upload_all_path = false;
                        break;
                    }else{
                        is_upload_all_path = false;
                    }
                }

                //发送
                if(buff.path_len != 0){
                    std::vector<char> send_buffer;
                    send_buffer.resize(buff.path_len + 4);
                    memcpy(send_buffer.data(), &cur_send_pos, 4);
                    memcpy(send_buffer.data() + 4, (const char *)buff.path_points.data(), buff.path_len);
                    auto ble_obj = ModelManager::Instance()->BleModel();
                    if(ble_obj){            
                        ble_obj->PubData((uint8_t)0x08, send_buffer.data(), buff.path_len + 4);
                    }
                }

                if(!is_upload_all_path){
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            is_upload_all_path = false;
        }

        uint64_t cur_time = GetCurrentTickMs();
        if(/*ConnectedStatus::bt_state() == 1 && */cur_time - last_send_path_time >= 100){
            last_send_path_time = cur_time;

            MowPath buff = {};
            if(!PathUtil::Instance()->GetPathData(12, buff, cur_real_path_pos, true)){
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }
            
            //发送
            uint32_t cur_send_pos = cur_real_path_pos-12;
            std::vector<char> send_buffer;
            send_buffer.resize(buff.path_len + 4);
            memcpy(send_buffer.data(), &cur_send_pos, 4);
            memcpy(send_buffer.data() + 4, (const char *)buff.path_points.data(), buff.path_len);
            auto ble_obj = ModelManager::Instance()->BleModel();
            if(ble_obj){            
                ble_obj->PubData((uint8_t)0x08, send_buffer.data(), buff.path_len + 4);
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    LOGD("MapHandle::UploadMappingPath() END=========");
    is_thread_finish = true;
}
