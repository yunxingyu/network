/**
 * @file iRobotMessageParser.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief iRobot消息解析器
 * @version 0.1
 * @date 2024-08-01
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#pragma once

#include <string>
#include <tuple>
#include <nlohmann/json.hpp>
#include "ld_log.h"

namespace iRobot {
namespace Iot {

// 解析结果结构
struct ParseResult {
    bool success;
    std::string command;
    nlohmann::json data;
    std::string error_message;
    
    ParseResult() : success(false) {}
    ParseResult(bool s, const std::string& cmd, const nlohmann::json& d, const std::string& err = "") 
        : success(s), command(cmd), data(d), error_message(err) {}
};

class iRobotMessageParser {
public:
    iRobotMessageParser();
    ~iRobotMessageParser();
    
    /**
     * @brief 解析IPC消息
     * @param json_str JSON格式的消息字符串
     * @return 解析结果
     */
    ParseResult ParseiRobotMessage(const std::string& json_str);
    
    /**
     * @brief 构建响应消息
     * @param command 命令名称
     * @param state 处理状态
     * @param data 响应数据
     * @param error_code 错误码
     * @param error_message 错误信息
     * @return JSON格式的响应字符串
     */
    std::string BuildResponse(const std::string& command, int state, 
                             const nlohmann::json& data = {}, int error_code = 0, 
                             const std::string& error_message = "");
    
    /**
     * @brief 构建心跳响应
     * @return 心跳响应JSON字符串
     */
    std::string BuildHeartbeatResponse();
    
    /**
     * @brief 构建状态响应
     * @param status_data 状态数据
     * @return 状态响应JSON字符串
     */
    std::string BuildStatusResponse(const nlohmann::json& status_data);
    
    /**
     * @brief 构建错误响应
     * @param command 命令名称
     * @param error_code 错误码
     * @param error_message 错误信息
     * @return 错误响应JSON字符串
     */
    std::string BuildErrorResponse(const std::string& command, int error_code, 
                                  const std::string& error_message);

private:
    /**
     * @brief 验证消息格式
     * @param json_obj JSON对象
     * @return 是否有效
     */
    bool ValidateMessageFormat(const nlohmann::json& json_obj);
    
    /**
     * @brief 提取命令和数据
     * @param json_obj JSON对象
     * @return 命令和数据
     */
    std::tuple<std::string, nlohmann::json> ExtractCommandAndData(const nlohmann::json& json_obj);

private:
    // 消息格式常量
    static const std::string FIELD_CMD;
    static const std::string FIELD_DATA;
    static const std::string FIELD_TIMESTAMP;
    static const std::string FIELD_MESSAGE_ID;
    
    // 响应格式常量
    static const std::string FIELD_STATE;
    static const std::string FIELD_SUCCESS;
    static const std::string FIELD_RESPONSE;
    static const std::string FIELD_ERROR_CODE;
    static const std::string FIELD_ERROR_MESSAGE;
};

} // namespace Iot
} // namespace iRobot 