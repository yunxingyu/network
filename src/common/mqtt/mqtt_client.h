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

namespace Net{

struct MqttConfigParam{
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

using MqttErrorCodeCallBack = std::function<void(int)>;
using MqttConnectCallBack = std::function<void(bool)>;
using MqttSubscribeCallBack = std::function<void(bool)>;
using MqttConnectFailedCallBack = std::function<void(int)>;
using MqttMessageCallBack = std::function<void(const std::string&, const std::string&)>;

class MqttClient
{
public:
    MqttClient();
    ~MqttClient();

    /**
     * @brief 初始化参数
     * @param aws_param 
     * @return true 
     * @return false 
     */
    bool OnInit(const MqttConfigParam& aws_param);

    /**
     * @brief 注册连接回调
     * @param callback 
     */
    void RegisterConnectionCallback(MqttConnectCallBack callback)
    {
        connection_callback_ = std::move(callback);
    }

    void RegisterSubscribeCallBack(MqttSubscribeCallBack callback) {
        subscribe_callback_ = std::move(callback);
    }

    /**
     * @brief 注册错误码回调
     * @param callback 
     */
    void RegisterErrorCodeCallback(MqttErrorCodeCallBack callback)
    {
        error_callback_ = std::move(callback);
    }

    /**
     * @brief 注册连接失败回调
     * @param callback 
     */
    void RegisterConnectFailedCallback(MqttConnectFailedCallBack callback)
    {
        connect_failed_ = std::move(callback);
    }

    /**
     * @brief 注册消息回调
     * @param callback 
     */
    void RegisterMessageCallback(MqttMessageCallBack callback)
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

    /**
     * @brief 设置连接首次消息标志
     * @param value true-设置为首次消息，false-清除首次消息标志
     * @note 在调用ReqIOTAllProps之前，需要将此标志设置为true，以便能够接收documents消息
     */
    void SetConnectFirstMsg(bool value) {
        is_connect_first_msg_ = value;
    }
private:
    void ReconnectThread();

    void ConnectClient();

    void DisconnectClient();

    bool SubscriberTopic();

    bool BuildMqtt();

    inline bool CheckParamValid();

    inline bool TlsInit(Io::TlsContextOptions& tlsConnectionOptions, Aws::Crt::Allocator* allocator);

    inline void ConnectionOptionInit(Mqtt5::Mqtt5ClientOptions& client_options);

    void SetConnected(bool connected) {
        is_connected_ = connected;
        is_subscribed_success_ = false;
        is_suber_finish_ = false;
        if (connection_callback_) {
            connection_callback_(connected);
        }
    }

private:
    MqttConfigParam aws_mqtt_config_param_;

    std::atomic<bool> is_connected_                 {false};
    std::atomic<bool> is_subscribed_success_        {false};
    std::atomic<bool> cmd_stop_                     {true};
    std::atomic<bool> stop_reconnect_thread_        {false};
    std::atomic<bool> is_reconnect_thread_running_  {false};
    std::atomic<bool> is_connect_first_msg_         {false};
    std::atomic<bool> is_suber_finish_              {false};
    std::atomic<bool> need_send_will_               {false};

    MqttConnectCallBack             connection_callback_;
    MqttMessageCallBack             message_callback_;
    MqttSubscribeCallBack           subscribe_callback_;
    MqttErrorCodeCallBack           error_callback_;
    MqttConnectFailedCallBack       connect_failed_;

    std::mutex client_mutex_;
    Aws::Crt::Allocator* g_allocator_ {nullptr};
    std::shared_ptr<Mqtt5::SubscribePacket> mqtt5_suber_topics_ {nullptr};
    std::shared_ptr<Mqtt5::Mqtt5Client> mqtt5_client_ptr_       {nullptr};

    std::atomic<uint64_t> send_msg_ms_          {0};    // 发送消息时间
    std::atomic<uint64_t> publish_success_ms_   {0};    // 消息发送成的时间
    std::atomic<uint64_t> will_send_time_ms_    {0};    // 遗嘱消息发送时间
};

}