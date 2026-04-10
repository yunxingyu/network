#pragma once

/**
 * @file task_execute.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief AWS事务处理
 * @version 0.2
 * @date 2026-04-07
 * @note 0.1版本：2024-08-06
 * @note 0.2版本：2026-04-07，重构指令队列处理，支持多线程并发处理
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */

#include <condition_variable>
#include <iostream>
#include <map>
#include <mutex>
#include <queue>
#include <set>
#include <functional>
#include <memory>
#include <thread>
#include "service_manager.h"
#include "mqtt_client.h"
#include "common_timer.h"
#include "protocol_covert.h"

namespace Aws{
namespace Iot{

class TaskExecute {

public:
    TaskExecute(std::shared_ptr<Net::MqttClient> mqtt_client_ptr);
    ~TaskExecute();
    
    /**
     * @brief MQTT接收消息
     * @param topic 
     * @param msg 
     */
    void ReceiveAwsMessage(const std::string& topic, const std::string& msg);

    /**
     * @brief MQTT连接回调
     * @param connected 
     */
    void ConnectedCallBack(bool connected);

    /**
     * @brief MQTT订阅回调
     * @param subscribed 
     */
    void SubscribeCallBack(bool subscribed);

    void MqttRecvErrorCode(int code);

    void ConnectedFailedCallBack(int code);

private:
    void PubStatus(nlohmann::json &root_json);  //发布状态
    void MqttTimeout();

    /**
     * @brief 指令队列项
     * @note cmd: 指令名称
     * @note json_data: 指令数据，JSON格式
     */
    struct PendingAwsCmd {
        std::string cmd;
        std::string json_data;
    };

    /**
     * @brief 指令队列处理线程
     * @note 线程安全
     */
    void CommandQueueWorker();
    /**
     * @brief 指令入队
     * 
     * @param cmd 
     * @param json_data 
     */
    void EnqueueAwsCommand(std::string cmd, std::string json_data);
    /**
     * @brief 单条指令处理
     * @note 处理逻辑：
     * 1. 根据cmd类型，调用相应的处理函数
     * 2. 处理函数返回处理结果，包括成功/失败、错误码、错误信息
     * 3. 根据处理结果，调用相应的响应函数
     * 4. 响应函数返回响应结果，包括成功/失败、错误码、错误信息
     * @param cmd 
     * @param json_data 
     */
    void ProcessSingleAwsCommand(const std::string &cmd, const std::string &json_data);

private:
    bool is_stop_thread_    {false};
    bool is_app_online_     {false};

    std::shared_ptr<Protocol::ProtocolCovert> protocol_covert_ptr_  {nullptr};  //协议转换
    std::shared_ptr<Net::MqttClient> mqtt_client_ptr_               {nullptr};  // MQTT客户端
    std::shared_ptr<CommonTimer> common_timer_ptr_                  {nullptr};  // 定时器

    std::set<std::string> working_ctrl_lst_;  //正在执行的任务

    std::queue<PendingAwsCmd> cmd_queue_;           // 指令队列
    std::mutex cmd_queue_mutex_;                    // 指令队列互斥锁
    std::condition_variable cmd_queue_cv_;          // 指令队列条件变量
    std::thread queue_worker_thread_;               // 指令队列处理线程
};

} // namespace Iot
} // namespace Aws