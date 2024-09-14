
#include "map_handle.h"
#include "event_service.h"
#include "ld_log.h"
#include "file_utils.h"
#include "dev_data_status.h"
#include "connect_status.h"
#include "path_util.h"
#include "date_time.h"
#include "model_manager.h"
#include "default_config.h"
#include "remote_map_manager.h"
#include <nlohmann/json.hpp>
#include <future>

#if IOT_PLATFORM == AWS_IOT
#include "ld_aws_push_data_define.h"
#endif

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
        return StartMapping(data);
        break;
    case LDCtrlCmd::MappingCtrlCmd::SWITCH:
        return SwitchMapping(data);
        break;
    case LDCtrlCmd::MappingCtrlCmd::STOP:
        return StopMapping(data);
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

    try{
        nlohmann::json json_data = data.area_info;
        str_area_info = json_data.dump();
    }
    catch(const nlohmann::json::parse_error& e){
        LOGE("area_set json parse error:%s",e.what());
        return -1;
    }

     if(!RemoteMapManager::Instance()->SaveMapAreaToFile(str_area_info)){
        LOGE("save map area to file failed");
        return -1;
    }

    DevDataStatus::need_send_area = true;
    EventBusService::Instance()->SendEvent(EV_ACTIVE_FORBID_AREA);
    return 0;
}

int MapHandle::exec_handle(LDCtrlCmd::DeleteMap data)
{
    LOGD("MapHandle::DeleteMap========= %d", EV_DELETE_MAP);
    EventBusService::Instance()->SendEvent(EV_DELETE_MAP);
    return 0;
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
        nlohmann::json root_json = {{"mapping_type", (int)data}}; 
        std::string str_data =  root_json.dump();     
        ble_obj->PubData((uint8_t)0x12, str_data.c_str(), str_data.length());
    }
#if IOT_PLATFORM == AWS_IOT
    auto iot_obj = ModelManager::Instance()->IotNetWorkModel();
    if(iot_obj){
        LdAwsPushData::DataInfo ld_aws_data_info;
        ld_aws_data_info.cmd = LdAwsPushData::EU_CtrlCmd::MAPPING_CLOSED;
        ld_aws_data_info.code = 0;
        ld_aws_data_info.data = {{"mapping_type", (int)data}};

        nlohmann::json root_json = ld_aws_data_info;
        std::string str_data =  root_json.dump();

        iot_obj->PushData(str_data.c_str(), str_data.length());
    }
#endif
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
                    PackBlePath(buff, cur_send_pos);   
                }

                if(!is_upload_all_path){
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            is_upload_all_path = false;
        }

        uint64_t cur_time = GetCurrentTickMs();
        if(ConnectedStatus::bt_state() == 1 && cur_time - last_send_path_time >= 2000){
            last_send_path_time = cur_time;

            MowPath buff = {};
            if(!PathUtil::Instance()->GetPathData(12, buff, cur_real_path_pos, true)){
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }

            int buff_size = buff.path_points.size();
            LOGD("MapHandle::UploadMappingPath() cur_real_path_pos=%d, buff_size=%d", cur_real_path_pos, buff_size);
            
            //发送
            uint32_t cur_send_pos = cur_real_path_pos-12;
            if(buff_size < 12){
                cur_send_pos = cur_real_path_pos - buff_size;
            }

            PackBlePath(buff, cur_send_pos); 
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    LOGD("MapHandle::UploadMappingPath() END=========");
    is_thread_finish = true;
}

void MapHandle::PackBlePath(MowPath& buff, uint32_t start_pos)
{
    std::vector<char> send_buffer;
    int buff_size = buff.path_points.size();
    int send_buffer_len = buff_size * sizeof(Point2D) + 4;

    send_buffer.resize(send_buffer_len);
    memcpy(send_buffer.data(), &start_pos, 4);
    memcpy(send_buffer.data() + 4, (const char *)buff.path_points.data(), buff_size*sizeof(Point2D));
    auto ble_obj = ModelManager::Instance()->BleModel();
    if(ble_obj){            
        ble_obj->PubData((uint8_t)0x08, send_buffer.data(), send_buffer_len);
    }
}
