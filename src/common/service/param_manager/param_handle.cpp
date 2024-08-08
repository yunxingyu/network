#include "param_handle.h"
#include <type_traits>

#include "service_manager.h"

void ParamHandle::OnInit()
{
    ReadParamFromFile();
    param_volume_.RegisterChangeCallback([&](ParamProtocol::ParamVolume data){
        WriteParamToFile();
    });

    param_anti_loss_switch_.RegisterChangeCallback([&](ParamProtocol::ParamAntiLossSwitch data){
        
        WriteParamToFile();
    });

    param_in_door_switch_.RegisterChangeCallback([&](ParamProtocol::ParamInDoorSwitch data){
        WriteParamToFile();
    });

    param_log_switch_.RegisterChangeCallback([&](ParamProtocol::ParamLogSwitch data){
        WriteParamToFile();
    });

    param_mow_config_.RegisterChangeCallback([&](ParamProtocol::ParamMowConfig data){
        WriteParamToFile();
    });

    param_music_package_.RegisterChangeCallback([&](ParamProtocol::ParamMusicPackage data){
        WriteParamToFile();
    }); 

    param_rain_config_.RegisterChangeCallback([&](ParamProtocol::ParamRainConfig data){
        WriteParamToFile();
    });

}

void ParamHandle::GetAllParam(std::list<ParamProtocol::ParamAnyType>& param_lst)
{
    param_volume_.reset();
    param_anti_loss_switch_.reset();
    param_in_door_switch_.reset();
    param_log_switch_.reset();
    param_mow_config_.reset();
    param_music_package_.reset();
    param_rain_config_.reset();

    param_lst.push_back(param_volume_());
    param_lst.push_back(param_anti_loss_switch_());
    param_lst.push_back(param_in_door_switch_());
    param_lst.push_back(param_log_switch_());
    param_lst.push_back(param_mow_config_());
    param_lst.push_back(param_music_package_());
    param_lst.push_back(param_rain_config_());
    param_lst.push_back(param_fw_config_);
}

void ParamHandle::GetChangedParam(std::list<ParamProtocol::ParamAnyType>& param_lst)
{
    if(param_volume_){
        param_volume_.reset();
        param_lst.push_back(param_volume_());
    }

    if(param_anti_loss_switch_){
        param_anti_loss_switch_.reset();
        param_lst.push_back(param_anti_loss_switch_());
    }

    if(param_in_door_switch_){
        param_in_door_switch_.reset();
        param_lst.push_back(param_in_door_switch_());
    }

    if(param_log_switch_){
        param_log_switch_.reset();
        param_lst.push_back(param_log_switch_());
    }

    if(param_mow_config_){
        param_mow_config_.reset();
        param_lst.push_back(param_mow_config_());
    }

    if(param_music_package_){
        param_music_package_.reset();
        param_lst.push_back(param_music_package_());
    }

    if(param_rain_config_){
        param_rain_config_.reset();
        param_lst.push_back(param_rain_config_());
    }
}

void ParamHandle::WriteParamToFile()
{
    std::lock_guard<std::mutex> lock(file_write_mutex_);
}

void ParamHandle::ReadParamFromFile()
{
    param_volume_.reset({0});
    param_anti_loss_switch_.reset({0});
    param_in_door_switch_.reset({0});
    param_log_switch_.reset({0});
    param_mow_config_.reset({0, 0, 0});
    param_music_package_.reset({0});
    param_rain_config_.reset({0});
    param_fw_config_.data = {"0.0.0.0", 0 , 0};
}
