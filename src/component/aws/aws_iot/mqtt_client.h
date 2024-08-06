#pragma once

/**
 * @file mqtt_client.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief MQTT客户端
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <aws/crt/UUID.h>
#include <aws/crt/mqtt/Mqtt5Client.h>
#include <aws/crt/mqtt/Mqtt5Packets.h>
#include <aws/crt/io/TlsOptions.h>
#include <string>
#include <vector>
#include <functional>
#include <thread>
#include <mutex>
#include <memory>

using namespace Aws::Crt;

namespace Aws{

namespace Iot{

struct AwsMqttConfigParam{
    std::string ca_file;
    std::string cert_file;
    std::string key_file;
    std::string sn;
    std::string host;
    uint32_t host_port;

    std::string will_topic;
    std::string will_payload;

    std::vector<std::string> suber_topics;
};

using AwsMqttConnectCallBack = std::function<void(bool)>;
using AwsMqttMessageCallBack = std::function<void(const std::string&, const std::string&)>;

class AwsMqttClient
{
public:
    AwsMqttClient();
    ~AwsMqttClient();

    /**
     * @brief 初始化参数
     * @param aws_param 
     * @return true 
     * @return false 
     */
    bool OnInit(AwsMqttConfigParam aws_param);

    /**
     * @brief 注册连接回调
     * @param callback 
     */
    void RegisterConnectionCallback(AwsMqttConnectCallBack& callback)
    {
        connection_callback_ = std::move(callback);
    }

    /**
     * @brief 注册消息回调
     * @param callback 
     */
    void RegisterMessageCallback(AwsMqttMessageCallBack& callback)
    {
        message_callback_ = std::move(callback);
    }

    /**
     * @brief 发送消息
     * @param topic 
     * @param payload 
     * @return true 
     * @return false 
     */
    bool Publish(const std::string& topic, const std::string& payload);
    
    /**
     * @brief 开始连接
     */
    void Start();

    /**
     * @brief 停止连接
     */
    void Stop();

    /**
     * @brief 重置URL
     * @param host 
     */
    bool Reset(const std::string& host);

    bool IsConnected()
    {
        return is_connected_;
    }
private:
    void ReconnectThread();

    void ConnectClient();

    void DisconnectClient();

    void SubscriberTopic();

    bool BuildMqtt();

    inline bool CheckParamValid();

    inline bool TlsInit(Io::TlsContextOptions& tlsConnectionOptions, Aws::Crt::Allocator* allocator);

    inline void ConnectionOptionInit(Mqtt5::Mqtt5ClientOptions& client_options);

    void SetConnected(bool connected)
    {
        is_connected_ = connected;
        is_subscribed_success_ = false;
        if(connection_callback_){
            connection_callback_(connected);
        }
    }

private:
    AwsMqttConfigParam aws_mqtt_config_param_;

    std::atomic<bool> is_connected_                 {false};
    std::atomic<bool> is_subscribed_success_        {false};
    std::atomic<bool> cmd_stop_                     {false};
    std::atomic<bool> stop_reconnect_thread_        {false};

    AwsMqttConnectCallBack           connection_callback_;
    AwsMqttMessageCallBack           message_callback_;

    std::mutex client_mutex_;
    Aws::Crt::Allocator* g_allocator_ {nullptr};
    std::shared_ptr<Mqtt5::SubscribePacket> mqtt5_suber_topics_ {nullptr};
    std::shared_ptr<Mqtt5::Mqtt5Client> mqtt5_client_ptr_       {nullptr};
};

}   // namespace Aws
}   // namespace Iot