#pragma once

/**
 * @file task_execute.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief AWS事务处理
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */

#include <iostream>
#include <map>
#include <set>
#include <functional>
#include <memory>
#include "service_manager.h"
#include "block_queue.h"
#include "mqtt_client.h"
#include "service_handle.h"
#include "common_timer.h"

namespace Aws{

namespace Iot{

struct ServiceData {
    std::string cmd;
    std::string msg;
};

class TaskExecute {

public:
    TaskExecute(std::shared_ptr<AwsMqttClient> mqtt_client_ptr);
    ~TaskExecute();

    /**
     * @brief 加载IOT节点事务管理器
     * @param service_manager_ptr 
     */
    void SetServiceManagerPtr(std::shared_ptr<ServiceManager> service_manager_ptr)
    {
        service_manager_ptr_ = service_manager_ptr;
        // 注册参数更改回调
        service_manager_ptr_->RegisterParamChangedCallback([&](std::list<ParamProtocol::ParamAnyType>& param_lst){
            PubChangedParamater(param_lst);
        });
    }

    /**
     * @brief Get the Service Manager Ptr object
     * @return std::shared_ptr<ServiceManager> 
     */
    std::shared_ptr<ServiceManager> GetServiceManagerPtr()
    {
        return service_manager_ptr_;
    }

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

private:
    /**
     * @brief AWS 消息处理线程
     */
    void HandleThread();

    /**
     * @brief 发布设备参数到IOT服务
     */
    void PubAllParamater();

    /**
     * @brief 发布更改参数到IOT服务
     * @param param_lst 
     */
    void PubChangedParamater(std::list<ParamProtocol::ParamAnyType>& param_lst);

    inline void PubParamater(std::list<ParamProtocol::ParamAnyType>& param_lst);

private:
    bool is_stop_thread_    {false};
    bool is_app_online_     {false};
    BlockQueue<ServiceData,100> message_queue_;     //消息队列
    std::set<std::string> executing_task_set_;      //正在执行的任务
    std::map<const::std::string, std::function<int(const std::string& msg)>> hand_map_;  //消息处理函数

    std::shared_ptr<ServiceManager> service_manager_ptr_         {nullptr};
    std::shared_ptr<AwsMqttClient> mqtt_client_ptr_              {nullptr};
    std::shared_ptr<CommonTimer> common_timer_ptr_               {nullptr};
};

} // namespace Iot
} // namespace Aws