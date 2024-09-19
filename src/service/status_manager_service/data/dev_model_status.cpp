#include "dev_model_status.h"
#include "dev_shm.h"
#include "data_protocol.h"
#include "data_common.h"
#include "base64_encode.h"

namespace DevModelStatus
{
ParamMonitor<EU_DevModel> dev_model         {EU_DevModel::IDLE};
ParamMonitor<std::string> curpath {""};
ParamMonitor<EU_MappingStatus> mapping_status   {EU_MappingStatus::IDLE};
OtaStatus ota_status                        {EU_OtaState::WAIT_DOWNLOAD, 0};
ParamMonitor<MowingStatus> mowing_status    {{0, 0}};  
int mow_zone;           // 割草划区任务状态

ParamMonitor<bool> ota_status_changed       {false};
int ota_upgrade_type {0};

bool need_send_cur_path {false};
int32_t last_send_path_time = GetCurrentTickMs();

void get_upgrading_status(nlohmann::json& root_json); //TODO: 获取固件升级进度
void get_mowing_info(); //TODO: 获取割草机信息
void get_curPath(nlohmann::json& root_json); //更新当前路径
void get_mow_zone_status(nlohmann::json& root_json); //更新割草划区任务状态

void change_ota_status()
{
    if(ota_status_changed()){
        ota_status_changed = false;
    }else{
        ota_status_changed = true;
    }
}

void on_init()
{
    // 获取设备状态
    ModUIBoardStatusFb mow_status;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_UI_BOARD_STATUS_FB, &mow_status);
    dev_model.reset((DevModelStatus::EU_DevModel)mow_status.MowerStatus);
}

void get_all_status(nlohmann::json& root_json) 
{
    root_json.merge_patch({{"mode", dev_model()}});
    get_upgrading_status(root_json);

    if(mapping_status) {
        root_json.merge_patch({{"mapping_status", mapping_status()}});
    } 

    if(dev_model() == EU_DevModel::ZONE_MOWING ||
               dev_model() == EU_DevModel::GLOBAL_MOWING ||
               dev_model() == EU_DevModel::POINT_MOWING) {

        get_mowing_info(); //TODO: 获取割草机信息
        root_json.merge_patch({{"mowing_status", mowing_status()}});
        root_json.merge_patch({{"mode", dev_model()}});
    }

    ModZoneMowStatusFb zone_mow_st;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_ZONE_MOW_STATUS_FB, &zone_mow_st);
    mow_zone = (int)zone_mow_st.zone_mow_status;
    root_json.merge_patch({ {"mow_zone", mow_zone}});
}


void get_changed_status(nlohmann::json& root_json) 
{
    if(dev_model) {
        dev_model.reset();
        root_json.merge_patch({{"mode", dev_model()}});
    }
    get_upgrading_status(root_json);

    if(mapping_status){
        mapping_status.reset();
        root_json.merge_patch({{"mapping_status", mapping_status()}});
    }

    if(dev_model() == EU_DevModel::ZONE_MOWING ||
               dev_model() == EU_DevModel::GLOBAL_MOWING ||
               dev_model() == EU_DevModel::POINT_MOWING) {
        
        get_mowing_info(); //TODO: 获取割草机信息
        if(mowing_status){
            root_json.merge_patch({{"mowing_status", mowing_status()}});
        }
    }

    get_curPath(root_json);
}  

void get_upgrading_status(nlohmann::json& root_json)
{
    // 静默升级不上保状态
    if(ota_upgrade_type == 1){
        return;
    }
    if(dev_model() == EU_DevModel::OTA){
        // 固件升级中，获取进度
        if(ota_status.ota_state != EU_OtaState::FAILED ||
        ota_status.ota_state != EU_OtaState::SUCCESS){

            if(ota_status.ota_state != EU_OtaState::SUCCESS ||
                ota_status.ota_state != EU_OtaState::FAILED){

                ota_status.ota_state = EU_OtaState::UPGRADING;
                ModOtaProgressFb ota_upgrade_progress;
                DevShmObj::dev_mod_shm.GetModByID(MOD_ID_OTA_PROGRESS_FB, &ota_upgrade_progress);

                if(ota_status.ota_progress != ota_upgrade_progress.total_progress){
                    ota_status.ota_progress = ota_upgrade_progress.total_progress;
                    root_json.merge_patch({{"ota_status", ota_status}});
                }
            }else{
                root_json.merge_patch({{"ota_status", ota_status}});
            }
        }
    }else if(ota_status_changed){
        std::cout << "ota_status_changed: " << (int)ota_status.ota_state << std::endl;
        root_json.merge_patch({{"ota_status", ota_status}});
        ota_status_changed.reset();
    }
}

void get_mowing_info()
{
    MowingStatus mowing_info;
    ModMowRecordFb mow_record_fb;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_MOW_RECORD, &mow_record_fb);

    mowing_info.mowing_time = mow_record_fb.mow_time;
    mowing_info.mowing_area = mow_record_fb.mow_area;

    mowing_status = mowing_info;
}

void get_curPath(nlohmann::json& root_json)
{
    static uint32_t pos = 0;
    if (need_send_cur_path ||
        dev_model() == EU_DevModel::GLOBAL_MOWING ||
        dev_model() == EU_DevModel::ZONE_MOWING ||
        dev_model() == EU_DevModel::POINT_MOWING ||
        dev_model() == EU_DevModel::BACK_TO_DOCK || 
        dev_model() == EU_DevModel::RESUME_POINT)
    {
        if(GetCurrentTickMs() - last_send_path_time < 2000){
            return;
        }
        need_send_cur_path = false;

        MowPath buff = {};
        if(!PathUtil::Instance()->GetPathData(12, buff, pos, true)){
            return;
        }
        int buff_size = buff.path_points.size();
        //发送
        uint32_t cur_send_pos = pos-12;
        if(buff_size < 12){
            cur_send_pos = pos - buff_size;
        }

        std::string str_path_data;
        PathUtil::Instance()-> ParsePathData(buff, cur_send_pos, str_path_data);
        root_json.merge_patch({ {"curpath", str_path_data}});
    }

    if(dev_model() ==EU_DevModel::MAPPING){
        MowPath buff = {};
        if(!PathUtil::Instance()->GetPathData(12, buff, pos, true)){
            return;
        }

        std::vector<char> send_buffer;
        int buff_size = buff.path_points.size();

        uint32_t cur_send_pos = pos-12;
        if(buff_size < 12){
            cur_send_pos = pos - buff_size;
        }

        int send_buffer_len = buff_size * sizeof(Point2D) + 4;

        send_buffer.resize(send_buffer_len);
        memcpy(send_buffer.data(), &cur_send_pos, 4);
        memcpy(send_buffer.data() + 4, (const char *)buff.path_points.data(), buff_size*sizeof(Point2D));

        std::vector<char> base64_buffer;
        base64_buffer.resize(send_buffer_len * 2);
        base64_encode((const uint8_t *)send_buffer.data(), send_buffer_len, base64_buffer.data());

        root_json.merge_patch({ {"mapping_path", base64_buffer.data()}});
    }
}

void get_mow_zone_status(nlohmann::json& root_json){
    ModZoneMowStatusFb zone_mow_st;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_ZONE_MOW_STATUS_FB, &zone_mow_st);
    int cur_mow_zone = (int)zone_mow_st.zone_mow_status;
    if(mow_zone != cur_mow_zone){
        mow_zone = cur_mow_zone;
        root_json.merge_patch({ {"mow_zone", mow_zone}});
    }
}

}