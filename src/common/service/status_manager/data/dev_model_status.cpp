#include "dev_model_status.h"

namespace DevModelStatus
{
ParamMonitor<EU_DevModel> dev_model     {EU_DevModel::IDLE};
OtaStatus ota_status                    {EU_OtaState::WAIT_DOWNLOAD, 0};
MowingStatus mowing_status              {0, 0};  

void on_init()
{
    
}

void get_all_status(nlohmann::json& root_json) 
{
    dev_model.reset();
    root_json.merge_patch({{"dev_model", dev_model()}});
    if(dev_model() == EU_DevModel::OTA) {
        root_json.merge_patch({{"ota_status", ota_status}});
    } 
    else if(dev_model() == EU_DevModel::MAPPING) {
        root_json.merge_patch({{"mapping_status", EU_MappingStatus::ACC_MAPPING}});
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
        root_json.merge_patch({{"dev_model", dev_model()}});
    }
    if(dev_model() == EU_DevModel::OTA) {
        root_json.merge_patch({{"ota_status", ota_status}});
    } 
    else if(dev_model() == EU_DevModel::MAPPING) {
        root_json.merge_patch({{"mapping_status", EU_MappingStatus::ACC_MAPPING}});
    } 
    else if(dev_model() == EU_DevModel::ZONE_MOWING ||
               dev_model() == EU_DevModel::GLOBAL_MOWING ||
               dev_model() == EU_DevModel::POINT_MOWING) {
        root_json.merge_patch({{"mowing_status", mowing_status}});
    }
}  


}