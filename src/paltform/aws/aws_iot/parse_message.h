#pragma once

/**
 * @file parse_message.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 协议解析
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <nlohmann/json.hpp>
#include <string>
#include <tuple>
#include <chrono>

namespace Aws
{

namespace Iot
{

namespace JsonParse
{

/**
 * @brief 原始AWS协议提取有效数据
 * @param message 
 * @param userId 
 * @param cmd 
 * @param data_json 
 * @return std::tuple<bool, std::string> 
 */
std::tuple<bool, std::string> ParseServiceMessageToJson(const std::string& message, std::string& cmd, std::string& data_json)
{
    try
    {
        nlohmann::json message_json = nlohmann::json::parse(message);
        cmd = message_json["state"]["reported"]["cmd"].get<std::string>();
        data_json = message_json["state"]["reported"]["data"].dump();
        return std::make_tuple(true, "");
    }
    catch (...)
    {
        return std::make_tuple(false, "parse message failed");
    }
}

/**
 * @brief 响应内容封装
 * @param cmd 
 * @param code 
 * @return std::string 
 */
std::string ParseReplyCodeMessage(const std::string& cmd, int code)
{
    nlohmann::json root_json;
    root_json = {{ "state", {{ "reported", {{ "cmd", cmd}, {"code",code }} }} }};
    return root_json.dump();
}

std::string ParseReplyCodeMessage(const std::string& cmd, int code, const std::string& data)
{
    nlohmann::json root_json;
    root_json = {{ "state", {{ "reported", {{ "cmd", cmd}, {"code",code }, {"data", data} } }} }};
    return root_json.dump();
}

/**
 * @brief 回复内容封装
 * @param cmd 
 * @return std::string 
 */
std::string ParseReplyStateMessage(const std::string& cmd)
{
    nlohmann::json root_json;
    root_json = {{ "state", {{ "reported", {{ "cmd", cmd}, {"state", 1 }} }} }};
    return root_json.dump();
}

std::string ParseUpdateStatusMessage(nlohmann::json& status_json)
{
    nlohmann::json root_json;
    root_json = {{ "state", {{ "reported",  status_json }} }};
    return root_json.dump();
}

}
}
}