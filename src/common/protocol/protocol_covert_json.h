#include "service_parse_base.h"
#include <nlohmann/json.hpp>

namespace ServiceProtocol{

class JsonParse : public ParseBase
{
public:

virtual std::pair<bool, VolumeConfig> parse_to_volume_config(const char* data, int len) override
{
    VolumeConfig stru_data;
    try{
        nlohmann::json root_json = nlohmann::json::parse(data);
        stru_data = root_json;
    }
    catch (nlohmann::json::parse_error& e){
        return {false, stru_data};   
    }
    return {true, stru_data};   
}

virtual std::pair<bool, DistributionNet> parse_to_distribute_net(const char* data, int len) override
{
    DistributionNet stru_data;
    try{
        nlohmann::json root_json = nlohmann::json::parse(data);
        stru_data = root_json;
    }
    catch (nlohmann::json::parse_error& e){
        return {false, stru_data};   
    }

    return {true, stru_data};   
}

};

}