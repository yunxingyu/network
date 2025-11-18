#include "irobot_task_execute.h"
#include <chrono>
#include <thread>
#include <algorithm>
#include "aws_iot_define.h"
#include "protocol_covert.h"
#include "business_service.h"
#include "status_manager_service.h"
#include "connect_status.h"
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"

namespace iRobot {
namespace Iot {

// 静态实例指针定义
iRobotTaskExecute* iRobotTaskExecute::current_instance_ = nullptr;

// 静态回调函数，用于C SDK
int iRobotTaskExecute::StaticMessageCallback(const char* json_str) {
    if (current_instance_ && json_str) {
        current_instance_->ProcessReceivedMessage(std::string(json_str));
        return 0;
    }
    return -1;
}

iRobotTaskExecute::iRobotTaskExecute(std::shared_ptr<LDSpace::iRobotIPCWrapper> ipc_wrapper)
    : ipc_wrapper_(ipc_wrapper)
    , message_parser_(std::make_shared<iRobotMessageParser>())
    , protocol_covert_ptr_(std::make_shared<Protocol::ProtocolCovert>())
    , is_running_(false)
    , is_connected_(false)
    , last_heartbeat_time_(0) {

    // TODO: 注册回调
    StatusManagerService::Instance()->RegisterStatusReportCallback(EU_PlatformType::IOT_PLATFORM, [this](nlohmann::json &root_json) {
        PubStatus(root_json);
    });
    
    LOGI("iRobotTaskExecute created");
}

iRobotTaskExecute::~iRobotTaskExecute() {
    Stop();
    LOGI("iRobotTaskExecute destroyed");
}

void iRobotTaskExecute::Init() {
    // 初始化SDK并注册回调
    InitIpcSdk();
    
    LOGI("iRobotTaskExecute initialized");
}

void iRobotTaskExecute::Start() {
    if (is_running_) {
        LOGW("iRobotTaskExecute is already running");
        return;
    }
    
    is_running_ = true;
    last_heartbeat_time_ = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    
    LOGI("iRobotTaskExecute started");
}

void iRobotTaskExecute::Stop() {
    if (!is_running_) {
        return;
    }
    
    is_running_ = false;
    is_connected_ = false;
    
    // 清理正在执行的命令
    {
        std::lock_guard<std::mutex> lock(working_commands_mutex_);
        working_commands_.clear();
    }
    
    // 清理正在执行的控制命令
    working_ctrl_lst_.clear();
    
    LOGI("iRobotTaskExecute stopped");
}



void iRobotTaskExecute::ProcessReceivedMessage(const std::string& json_str) {
    if (!is_running_) {
        LOGE("TaskExecute is not running, cannot process message");
        return;
    }

    if (ConnectedStatus::iot_state() != 1) {
        ConnectedStatus::iot_state = 1;
        LOGI("iRobot IPC connection established (received first message)");
    }
    
    LOGD("Processing received message: %s", json_str.c_str());
    
    // 解析消息
    ParseResult parse_result = message_parser_->ParseiRobotMessage(json_str);
    if (!parse_result.success) {
        LOGE("Failed to parse message: %s", parse_result.error_message.c_str());
        SendErrorResponse(-1, parse_result.error_message);
        return;
    }
    
    // 检查命令是否正在执行
    {
        std::lock_guard<std::mutex> lock(working_commands_mutex_);
        if (working_commands_.find(parse_result.command) != working_commands_.end()) {
            LOGE("Command %s is already being processed", parse_result.command.c_str());
            SendErrorResponse(-2, "Command is already being processed");
            return;
        }
        working_commands_.insert(parse_result.command);
    }
    
    // 使用Protocol::protocol_map查询命令，与AWS IoT保持一致
    auto itor = Protocol::protocol_map.find(parse_result.command);
    if (itor != Protocol::protocol_map.end()) {
        auto iot_cmd = itor->second;
        LDCtrlCmd::ProtocolAnyType protocol_data;
        
        // 将JSON数据转换为字符串
        std::string json_data = parse_result.data.dump();
        
        // 使用CovertToProtocolData转换
        bool bRet = protocol_covert_ptr_->CovertToProtocolData(iot_cmd, Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON,
                                                               json_data.c_str(), std::strlen(json_data.c_str()), protocol_data);

        if (!bRet) {
            // 协议转换失败
            SendErrorResponse(100, "protocol covert failed");
            return;
        }

        // 执行命令，与AWS IoT保持一致
        auto exec_func = [&](auto &&arg) {
            int ret = 0;
            // 耗时任务处理
            if (parse_result.command == "voice_set" || parse_result.command == "ota_start" || parse_result.command == "silent_ota") {
                if (working_ctrl_lst_.find(parse_result.command) == working_ctrl_lst_.end()) {
                    working_ctrl_lst_.insert(parse_result.command);

                    auto protocol_data = arg;
                    std::thread([this, parse_result, protocol_data]() {
                        BusinessService::Instance()->exec_handle(protocol_data);

                        auto itor = working_ctrl_lst_.find(parse_result.command);
                        if (working_ctrl_lst_.find(parse_result.command) != working_ctrl_lst_.end()) {
                            working_ctrl_lst_.erase(itor);
                        }
                    }).detach();
                } else {
                    ret = 100;
                }
            } else {
                ret = BusinessService::Instance()->exec_handle(arg);
            }
            
            // 构建响应并发送
            nlohmann::json response_data;
            response_data["ret"] = ret;
            response_data["cmd"] = parse_result.command;
            response_data["timestamp"] = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            
            std::string response = message_parser_->BuildResponse(parse_result.command, ret, response_data);
            SendResponse(response);
        };

        std::visit(exec_func, protocol_data);
    } else {
        // 命令不在协议映射中，直接返回错误
        LOGE("Command not found in protocol map: %s", parse_result.command.c_str());
        SendErrorResponse(-4, "Unknown command: " + parse_result.command);
    }
    
    // 移除正在执行的命令
    {
        std::lock_guard<std::mutex> lock(working_commands_mutex_);
        working_commands_.erase(parse_result.command);
    }
}

void iRobotTaskExecute::SendResponse(const std::string& response) {
    if (!ipc_wrapper_) {
        LOGE("IPC wrapper is null, cannot send response");
        return;
    }
    
    LOGD("Sending response: %s", response.c_str());
    int ret = ipc_wrapper_->send(response);
    if (ret != 0) {
        LOGE("Failed to send response, error code: %d", ret);
        // TODO: 处理发送失败的情况,发送失败应该重发
    }
}

void iRobotTaskExecute::SendErrorResponse(int error_code, const std::string& error_message) {
    LOGE("Sending error response - code: %d, message: %s", error_code, error_message.c_str());
    
    nlohmann::json error_data;
    error_data["error_code"] = error_code;
    error_data["error_message"] = error_message;
    
    std::string response = message_parser_->BuildResponse("error", false, {}, error_code, error_message);
    SendResponse(response);
}

bool iRobotTaskExecute::IsConnected() const {
    return is_connected_ && is_running_;
}

void iRobotTaskExecute::InitIpcSdk() {
    if (!ipc_wrapper_) {
        LOGE("IPC wrapper is null, cannot initialize SDK");
        return;
    }
    
    // 设置当前实例指针
    current_instance_ = this;
    
    // 创建回调配置
    irobotsdk_callback_config_t callback_config;
    
    // 使用静态函数作为回调
    callback_config.received_pdata_callback = StaticMessageCallback;
    
    // 初始化IPC连接，同时设置回调
    bool ret = ipc_wrapper_->init(IROBOTSDK_DEFAULT_UPSTREAM_SOCKET_PATH, 
                                 IROBOTSDK_DEFAULT_DOWNSTREAM_SOCKET_PATH, 
                                 &callback_config);
    if (!ret) {
        LOGE("Failed to initialize IPC SDK");
    } else {
        LOGI("IPC SDK initialized successfully with callbacks");
    }
}

void iRobotTaskExecute::PubStatus(nlohmann::json &root_json) {
    if (ipc_wrapper_) {
        std::string str_state = root_json.dump();
        Json::Value data;
        JsoncppParseRead::ReadStringToJson(str_state, data);
        Json::FastWriter writer;
        std::string json_string = writer.write(data);

        LOGD("publish status: (iRobot): %s", json_string.c_str());
        
        int ret = ipc_wrapper_->send(root_json.dump());
        if (ret == 0) {
            LOGI("iRobot IPC connection established (first successful status publish)");
        }
    }
}


} // namespace Iot
} // namespace iRobot 