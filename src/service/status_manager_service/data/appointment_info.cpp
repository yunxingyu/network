#include "appointment_info.h"
#include <file_utils.h>
extern "C" {
    #include <stdio.h>
    #include <unistd.h>
}
#include "ld_log.h"

#define TIMING_CONFIG      "/tmp/run/config/time_setting.json" //时间设置的文件
namespace AppointmentInfo
{

ParamMonitor<bool> appointment_changed  {true};

void get_appointment_info(nlohmann::json& root_json);

void on_init()
{
    
}

void change_status()
{
    if(appointment_changed()){
        appointment_changed = false;
    }
    else{
        appointment_changed = true;
    }
}

void get_all_status(nlohmann::json& root_json) 
{
    get_appointment_info(root_json);
}

void get_changed_status(nlohmann::json& root_json) 
{
    if(appointment_changed){
            LOGD("get changed status");

        appointment_changed.reset();
        get_appointment_info(root_json);
    }
}

void get_appointment_info(nlohmann::json& root_json)
{
    std::string appointment_file = TIMING_CONFIG;
    if(access(appointment_file.c_str(), F_OK | R_OK) != 0){
        LOGE("appointment file not exist");
        return;
    }

    try{
        nlohmann::json appointment_json;
        std::ifstream jfile(appointment_file.c_str());
        jfile >> appointment_json;
        jfile.close();

        root_json.merge_patch({{"appointment", appointment_json}});
    }
    catch (nlohmann::json::parse_error& e){
        std::cout << "parse appointment error: " << e.what() << std::endl;
    }
}

}