#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <tuple>

namespace Aws
{

namespace Iot
{

namespace JsonParse
{

std::tuple<bool, std::string> ParseServiceMessageToJson(const std::string& message, const std::string& userId, std::string& cmd, std::string& data_json)
{
    try
    {
        nlohmann::json message_json = nlohmann::json::parse(message);

        int generation = message_json["state"]["reported"]["generation"].get<int>();
        if(generation != 2){
            return std::make_tuple(false, "generation is not 2");
        }

        std::string user_id = message_json["state"]["reported"]["generation"].get<std::string>();
        if(user_id != userId){
            return std::make_tuple(false, "userid is not correct");
        }

        cmd = message_json["state"]["reported"]["cmd"].get<std::string>();
        data_json = message_json["state"]["reported"]["data"].dump();
        return std::make_tuple(true, "");
    }
    catch (...)
    {
        return std::make_tuple(false, "parse message failed");
    }
}


std::string ParseReplyCodeMessage(const std::string& cmd, int code)
{
    nlohmann::json root_json;
    root_json = { "state", { "reported", { "cmd", cmd, "code", code } }};
    return root_json.dump();
}

std::string ParseReplyStateMessage(const std::string& cmd)
{
    nlohmann::json root_json;
    root_json = { "state", { "reported", { "cmd", cmd, "state", 1 } }};
    return root_json.dump();
}

}
}
}