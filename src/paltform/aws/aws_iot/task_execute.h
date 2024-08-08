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
#include "mqtt_client.h"
#include "common_timer.h"
#include "protocol_covert.h"

namespace Aws{
namespace Iot{

class TaskExecute {

public:
    TaskExecute(std::shared_ptr<Net::MqttClient> mqtt_client_ptr, std::shared_ptr<ServiceManager> service_manager_ptr);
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

private:

    // /**
    //  * @brief 发布设备参数到IOT服务
    //  */
    // void PubAllParamater();

    // /**
    //  * @brief 发布更改参数到IOT服务
    //  * @param param_lst 
    //  */
    // void PubChangedParamater(std::list<ParamProtocol::ParamAnyType>& param_lst);

    // inline void PubParamater(std::list<ParamProtocol::ParamAnyType>& param_lst);

private:
    bool is_stop_thread_    {false};
    bool is_app_online_     {false};
    std::map<const::std::string, std::function<int(const std::string& msg)>> hand_map_;  //消息处理函数

    std::shared_ptr<Protocol::ProtocolCovert> protocol_covert_ptr_  {nullptr};  //协议转换
    std::shared_ptr<ServiceManager> service_manager_ptr_            {nullptr};  //服务管理
    std::shared_ptr<Net::MqttClient> mqtt_client_ptr_               {nullptr};  // MQTT客户端
    std::shared_ptr<CommonTimer> common_timer_ptr_                  {nullptr};  // 定时器
};

} // namespace Iot
} // namespace Aws