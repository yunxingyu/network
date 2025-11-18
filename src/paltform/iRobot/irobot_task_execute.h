/**
 * @file irobot_task_execute.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief iRobot消息处理任务执行器
 * @version 0.1
 * @date 2025-08-20
 * @copyright Copyright (c) {2025} 深圳乐动机器人版权所有
 */
#pragma once

#include <iostream>
#include <map>
#include <set>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#include <mutex>
#include <chrono>
#include <cstdint>
#include "irobot_ipc_wrapper.h"
#include "irobot_parse_message.h"
#include "ld_log.h"
#include "protocol_covert.h"

namespace iRobot {
namespace Iot {

// 消息处理结果
struct MessageResult {
    bool success;
    std::string response;
    int error_code;
    std::string error_message;
    
    MessageResult() : success(false), error_code(0) {}
    MessageResult(bool s, const std::string& r, int ec = 0, const std::string& em = "") 
        : success(s), response(r), error_code(ec), error_message(em) {}
};

// 命令处理函数类型
using CommandHandler = std::function<MessageResult(const std::string&, const nlohmann::json&)>;

class iRobotTaskExecute {
public:
    explicit iRobotTaskExecute(std::shared_ptr<LDSpace::iRobotIPCWrapper> ipc_wrapper);
    ~iRobotTaskExecute();
    
    /**
     * @brief 初始化任务执行器
     */
    void Init();
    
    /**
     * @brief 启动任务执行器
     */
    void Start();
    
    /**
     * @brief 停止任务执行器
     */
    void Stop();
    

    
    /**
     * @brief 处理接收到的IPC消息
     * @param json_str JSON格式的消息字符串
     */
    void ProcessReceivedMessage(const std::string& json_str);
    
    /**
     * @brief 发送响应消息
     * @param response 响应内容
     */
    void SendResponse(const std::string& response);
    
    /**
     * @brief 发送错误响应
     * @param error_code 错误码
     * @param error_message 错误信息
     */
    void SendErrorResponse(int error_code, const std::string& error_message);
    
    /**
     * @brief 检查是否连接
     */
    bool IsConnected() const;

private:
    /**
     * @brief 初始化IPC SDK并注册回调
     */
    void InitIpcSdk();
    
    /**
     * @brief 发布状态
     * 
     * @param root_json 
     */
    void PubStatus(nlohmann::json &root_json);

private:
    std::shared_ptr<LDSpace::iRobotIPCWrapper> ipc_wrapper_;
    std::shared_ptr<iRobotMessageParser> message_parser_;
    std::shared_ptr<Protocol::ProtocolCovert> protocol_covert_ptr_;  // 协议转换器
    
    std::set<std::string> working_commands_;  // 正在执行的命令
    std::set<std::string> working_ctrl_lst_;  // 正在执行的控制命令列表
    
    std::atomic<bool> is_running_;
    std::atomic<bool> is_connected_;    // 是否连接，即iRobot-iot是否上线（UDP socket 需要通过实际的数据交互来判断连接是否可用，收到消息表示iRobot上线）
    std::atomic<uint64_t> last_heartbeat_time_;
    
    std::mutex working_commands_mutex_;
    
    // 静态实例指针，用于C回调函数访问实例
    static iRobotTaskExecute* current_instance_;
    
    // 静态回调函数，用于C SDK
    static int StaticMessageCallback(const char* json_str);
};

} // namespace Iot
} // namespace iRobot 