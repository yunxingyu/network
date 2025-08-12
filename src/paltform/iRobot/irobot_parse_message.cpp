#include "irobot_parse_message.h"
#include <chrono>
#include <sstream>
#include <iomanip>

namespace iRobot {
namespace Iot {

// 静态常量定义
const std::string iRobotMessageParser::FIELD_CMD = "cmd";
const std::string iRobotMessageParser::FIELD_DATA = "data";
const std::string iRobotMessageParser::FIELD_TIMESTAMP = "timestamp";
const std::string iRobotMessageParser::FIELD_MESSAGE_ID = "message_id";

const std::string iRobotMessageParser::FIELD_STATE = "state";
const std::string iRobotMessageParser::FIELD_SUCCESS = "success";
const std::string iRobotMessageParser::FIELD_RESPONSE = "response";
const std::string iRobotMessageParser::FIELD_ERROR_CODE = "error_code";
const std::string iRobotMessageParser::FIELD_ERROR_MESSAGE = "error_message";

iRobotMessageParser::iRobotMessageParser() {
}

iRobotMessageParser::~iRobotMessageParser() {
}

ParseResult iRobotMessageParser::ParseiRobotMessage(const std::string& json_str) {
    try {
        // 解析JSON字符串
        nlohmann::json json_obj = nlohmann::json::parse(json_str);
        
        // 验证消息格式
        if (!ValidateMessageFormat(json_obj)) {
            return ParseResult(false, "", {}, "Invalid message format");
        }
        
        // 提取命令和数据
        auto [command, data] = ExtractCommandAndData(json_obj);
        
        if (command.empty()) {
            return ParseResult(false, "", {}, "Missing command field");
        }
        
        LOGD("Parsed message - command: %s, data: %s", command.c_str(), data.dump().c_str());
        return ParseResult(true, command, data);
        
    } catch (const nlohmann::json::parse_error& e) {
        LOGE("JSON parse error: %s", e.what());
        return ParseResult(false, "", {}, "JSON parse error: " + std::string(e.what()));
    } catch (const std::exception& e) {
        LOGE("Message parse error: %s", e.what());
        return ParseResult(false, "", {}, "Message parse error: " + std::string(e.what()));
    }
}

std::string iRobotMessageParser::BuildResponse(const std::string& command, int state, 
                                              const nlohmann::json& data, int error_code, 
                                              const std::string& error_message) {
    nlohmann::json response;
    
    // 获取当前时间戳
    auto now = std::chrono::system_clock::now();
    auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();
    
    response[FIELD_CMD] = command;
    response[FIELD_STATE] = state;
    response[FIELD_SUCCESS] = state == 1 ? true : false;
    response[FIELD_TIMESTAMP] = timestamp;
    
    if (state != 1) {
        response[FIELD_ERROR_CODE] = error_code;
        response[FIELD_ERROR_MESSAGE] = error_message;
    }
    
    return response.dump();
}

std::string iRobotMessageParser::BuildHeartbeatResponse() {
    nlohmann::json heartbeat_data;
    heartbeat_data["status"] = "alive";
    heartbeat_data["timestamp"] = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    
    return BuildResponse("heartbeat", 1, heartbeat_data);
}

std::string iRobotMessageParser::BuildStatusResponse(const nlohmann::json& status_data) {
    return BuildResponse("status_query", 1, status_data);
}

std::string iRobotMessageParser::BuildErrorResponse(const std::string& command, int error_code, 
                                                   const std::string& error_message) {
    return BuildResponse(command, 0, {}, error_code, error_message);
}

bool iRobotMessageParser::ValidateMessageFormat(const nlohmann::json& json_obj) {
    // 检查是否为对象
    if (!json_obj.is_object()) {
        LOGE("Message is not a JSON object");
        return false;
    }
    
    // 检查必需字段
    if (!json_obj.contains(FIELD_CMD)) {
        LOGE("Message missing command field");
        return false;
    }
    
    if (!json_obj[FIELD_CMD].is_string()) {
        LOGE("Command field is not a string");
        return false;
    }
    
    // 检查可选字段
    if (json_obj.contains(FIELD_DATA) && !json_obj[FIELD_DATA].is_object()) {
        LOGE("Data field is not an object");
        return false;
    }
    
    return true;
}

std::tuple<std::string, nlohmann::json> iRobotMessageParser::ExtractCommandAndData(const nlohmann::json& json_obj) {
    std::string command = json_obj[FIELD_CMD].get<std::string>();
    nlohmann::json data = json_obj.value(FIELD_DATA, nlohmann::json::object());
    
    return std::make_tuple(command, data);
}

} // namespace Iot
} // namespace iRobot 