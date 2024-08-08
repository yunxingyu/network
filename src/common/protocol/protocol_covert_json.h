#pragma once

#include "protocol_covert_base.h"
#include <nlohmann/json.hpp>

namespace Protocol{

class ProtocolCovertJson : public ProtocolCovertBase
{
public:

virtual bool covert_to_protocol(const char* data, int len, VolumeConfig& protocol_data)
{
    try{
        nlohmann::json root_json = nlohmann::json::parse(data);
        protocol_data = root_json;
    }
    catch (nlohmann::json::parse_error& e){
        return false;   
    }
    return true;  
}

virtual bool covert_to_protocol(const char* data, int len, DistributionNet& protocol_data)
{
    try{
        nlohmann::json root_json = nlohmann::json::parse(data);
        protocol_data = root_json;
    }
    catch (nlohmann::json::parse_error& e){
        return false;   
    }

    return true;  
}

};

}