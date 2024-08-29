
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
    int ret = EventBusService::Instance()->SendEvent(EV_DELETE_MAP);
    if(ret != 0){
        LOGE("send delete_map event failed");
        return -1;
    }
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
    if(stop_thread && is_thread_finish){
        std::thread(&MapHandle::UploadMappingPath, this).detach();
    }
}

void MapHandle::StopUploadMappingPathThread()
{
    stop_thread = true;
}

void MapHandle::SendMappingPathClosed(uint8_t data)
{
    auto ble_obj = ModelManager::Instance()->BleModel();
    if(ble_obj){            
        ble_obj->PubData((uint8_t)0x12, (char*)(&data), 1);
    }
}

int MapHandle::StartMapping(LDCtrlCmd::MappingCtrl& data)
{
    if(data.mapping_type == LDCtrlCmd::MappingType::ACC){
        int ret = EventBusService::Instance()->SendEvent(EV_APP_START_ACC_MAP);
        if(ret != 0){
            LOGE("send app_start_acc_map event failed");
            return -1;
        }
    }
    else if(data.mapping_type == LDCtrlCmd::MappingType::REMOTE){
        int ret = EventBusService::Instance()->SendEvent(EV_START_REMOTE_CTRL_BUILD_MAP);
        if(ret != 0){
            LOGE("send start_remote_ctrl_build_map event failed");
            return -1;
        }
    }
    else if(data.mapping_type == LDCtrlCmd::MappingType::REMOTE_AREA){
        int ret = EventBusService::Instance()->SendEvent(EV_START_BUILD_FORBID_CMD);
        if(ret != 0){
            LOGE("send start_area_ctrl_build_map event failed");
            return -1;
        }
    }else{
        LOGE("unknown mapping type");
        return -1;
    }

    StartUploadMappingPathThread();
    return 0;
}

int MapHandle::StopMapping(LDCtrlCmd::MappingCtrl& data)
{
    int ret = EventBusService::Instance()->SendEvent(EV_STOP_REMOTE_CTRL_BUILD_MAP);
    if(ret != 0){
        LOGE("send stop_remote_ctrl_build_map event failed");
        return -1;
    }
    StopUploadMappingPathThread();
    return 0;
}

int MapHandle::SwitchMapping(LDCtrlCmd::MappingCtrl& data)
{
    // 暂不支持
    LOGE("switch mapping");
    return 0;
}

int MapHandle::GetAllPath(LDCtrlCmd::MappingCtrl& data)
{
    std::vector<char> buffer;
    uint32_t cur_start_pos = 0;

    if(!PathUtil::Instance()->GetMappingPathData(0, buffer, cur_start_pos)){
        return -1;
    }

    std::future<void> fut = std::async(std::launch::async, [this, buffer](){
        auto ble_obj = ModelManager::Instance()->BleModel();
        if(ble_obj){            
            ble_obj->PubData((uint8_t)0x07, buffer.data(), buffer.size());
        }
    });
    return 0;
}


void MapHandle::UploadMappingPath()
{
    uint64_t last_send_path_time = 0;
    uint64_t cur_time = GetCurrentTickMs();

    while(!stop_thread)
    {   
        if(ConnectedStatus::bt_state() == 1 && cur_time - last_send_path_time >= 1000){
            last_send_path_time = cur_time;

            std::vector<char> buffer;
            uint32_t cur_start_pos = 0;

            if(!PathUtil::Instance()->GetMappingPathData(12, buffer, cur_start_pos)){
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }

            auto ble_obj = ModelManager::Instance()->BleModel();
            if(ble_obj){            
                ble_obj->PubData((uint8_t)0x08, buffer.data(), buffer.size());
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
}
