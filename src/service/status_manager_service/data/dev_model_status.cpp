#include "dev_model_status.h"
#include "dev_shm.h"
#include "data_protocol.h"

namespace DevModelStatus
{
ParamMonitor<EU_DevModel> dev_model     {EU_DevModel::IDLE};
ParamMonitor<EU_MappingStatus> mapping_status   {EU_MappingStatus::IDLE};
OtaStatus ota_status                    {EU_OtaState::WAIT_DOWNLOAD, 0};
MowingStatus mowing_status              {0, 0};  
ParamMonitor<bool> ota_status_changed   {false};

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
    
}
void get_all_status(nlohmann::json& root_json) 
{
    root_json.merge_patch({{"mode", dev_model()}});
    get_upgrading_status(root_json);

    if(dev_model() == EU_DevModel::MAPPING) {
        root_json.merge_patch({{"mapping_status", mapping_status()}});
    } 
    else if(dev_model() == EU_DevModel::ZONE_MOWING ||
               dev_model() == EU_DevModel::GLOBAL_MOWING ||
               dev_model() == EU_DevModel::POINT_MOWING) {
        root_json.merge_patch({{"mowing_status", mowing_status}});
    }
}


void get_changed_status(nlohmann::json& root_json) 
{
    if(dev_model) {
        dev_model.reset();
        root_json.merge_patch({{"mode", dev_model()}});
    }
    get_upgrading_status(root_json);

    if(dev_model() == EU_DevModel::MAPPING) {
        root_json.merge_patch({{"mapping_status", mapping_status()}});
    } 
    else if(dev_model() == EU_DevModel::ZONE_MOWING ||
               dev_model() == EU_DevModel::GLOBAL_MOWING ||
               dev_model() == EU_DevModel::POINT_MOWING) {
        root_json.merge_patch({{"mowing_status", mowing_status}});
    }
}  

void get_upgrading_status(nlohmann::json& root_json)
{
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

}