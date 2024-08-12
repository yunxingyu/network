#include "appointment_info.h"

namespace AppointmentInfo
{

ParamMonitor<bool> appointment_changed  {true};

void get_appointment_info(nlohmann::json& root_json);

void on_init()
{
    
}

void change_status()
{
    if(appointment_changed){
        appointment_changed = false;
    }
    else{
        appointment_changed = true;
    }
}

void get_all_status(nlohmann::json& root_json) 
{
    appointment_changed.reset();
    get_appointment_info(root_json);
}

void get_changed_status(nlohmann::json& root_json) 
{
    if(appointment_changed){
        appointment_changed.reset();
        get_appointment_info(root_json);
    }
}

void get_appointment_info(nlohmann::json& root_json)
{
    nlohmann::json file_json;
 
    std::ifstream file("example.json");
     if (!file.is_open()) {
        std::cerr << "无法打开文件" << std::endl;
        return;
    }

    try{
        file_json = nlohmann::json::parse(file);
        file.close();
    }
    catch (nlohmann::json::parse_error& e){
        file.close();
        return;   
    }

    root_json.merge_patch({{"appointment", file_json}});
}

}