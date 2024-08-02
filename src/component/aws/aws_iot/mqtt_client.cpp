#include "mqtt_client.h"
extern "C" {
    #include <aws/common/error.h>
    #include <stdio.h>
    #include <unistd.h>
}
#include <iostream>
#include <fstream>

using namespace Aws::Crt;

namespace Aws{

namespace Iot{

AwsMqttClient::AwsMqttClient() 
{
    g_allocator_ = Aws::Crt::DefaultAllocator();
    aws_mqtt_library_init(g_allocator_);
}

AwsMqttClient::~AwsMqttClient() 
{
    stop_reconnect_thread_ = true;
    DisconnectClient();

    g_allocator_ = nullptr;
    aws_mqtt_library_clean_up();
}

bool AwsMqttClient::OnInit(AwsMqttConfigParam aws_param) 
{ 
    aws_mqtt_config_param_ = aws_param;

    mqtt5_suber_topics_ = std::make_shared<Mqtt5::SubscribePacket>();
    int suber_count = aws_mqtt_config_param_.suber_topics.size();
    if(suber_count > 0){
        for(int i = 0; i < suber_count; i++){
            Aws::Crt::String suber_topic = Aws::Crt::String(aws_mqtt_config_param_.suber_topics[i]);
            Mqtt5::Subscription sub_option(suber_topic, Mqtt5::QOS::AWS_MQTT5_QOS_AT_LEAST_ONCE);
            sub_option.WithNoLocal(true);
            mqtt5_suber_topics_->WithSubscription(std::move(sub_option));
        }
    }

    std::thread(&AwsMqttClient::ReconnectThread, this).detach();

    if(!BuildMqtt()){
        std::cout << "BuildMqtt failed" << std::endl;
        return false;
    }

    return true; 
}

bool AwsMqttClient::Publish(const std::string& topic, const std::string& payload)
{
    Aws::Crt::String topic_msg = Aws::Crt::String(payload);
    Aws::Crt::String topic_crt = Aws::Crt::String(topic);
    ByteCursor payload_crt = ByteCursorFromString(topic_msg);
    std::shared_ptr<Mqtt5::PublishPacket> publish = std::make_shared<Mqtt5::PublishPacket>(
        topic_crt, payload_crt, Mqtt5::QOS::AWS_MQTT5_QOS_AT_LEAST_ONCE);
    
    auto onPublishComplete = [](int, std::shared_ptr<Aws::Crt::Mqtt5::PublishResult> result) {
        if (!result->wasSuccessful()) {
            std::cout << "Publish failed with error_code: " << result->getErrorCode() << std::endl;
        }
        else if (result != nullptr)  {
            std::shared_ptr<Mqtt5::PubAckPacket> pubAck = std::dynamic_pointer_cast<Mqtt5::PubAckPacket>(result->getAck());
            if (pubAck->getReasonCode() != 0) {
                std::cout << "Publish failed with PubACK reason code: " << pubAck->getReasonCode() << " : "<< pubAck->getReasonString()->c_str() << std::endl;
            }else{
                std::cout << "Publish success" << std::endl;
            }
        };
    };

    {
        std::lock_guard<std::mutex> locker(client_mutex_);
        if(mqtt5_client_ptr_ == nullptr || !is_connected_){
            return false;
        }
        if (!mqtt5_client_ptr_->Publish(publish, onPublishComplete)) {
            std::cout << "Publish failed" << std::endl;
            return false;
        }
    }

    return true;
}

void AwsMqttClient::Start()
{
    std::cout << "Start ..." << std::endl;
    cmd_stop_ = false;
}

void AwsMqttClient::Stop()
{
    std::cout << "Stop ..." << std::endl;
    cmd_stop_ = true;
}

bool AwsMqttClient::Reset(const std::string& host)
{
    std::cout << "Reset mqtt client" << std::endl;
    if(aws_mqtt_config_param_.host == host){
        std::cout << "Same host, no need to reset" << std::endl;
        return true;
    }

    {
        std::lock_guard<std::mutex> lock(client_mutex_);
        if(mqtt5_client_ptr_){
            mqtt5_client_ptr_.reset();
            mqtt5_client_ptr_ = nullptr;
        }
    }

    SetConnected(false);
    aws_mqtt_config_param_.host = host;

    if(!BuildMqtt()){
        std::cout << "Build mqtt client failed" << std::endl;
        return false;
    }
    Start();
    return true;
}

void AwsMqttClient::ReconnectThread()
{
    while (!stop_reconnect_thread_) {
        
        if(mqtt5_client_ptr_ == nullptr){
            std::cout << "mqtt5_client_ptr_ is null" << std::endl;
            std::this_thread::sleep_for(std::chrono::seconds(3));
        }

        if(cmd_stop_ && is_connected_){
            DisconnectClient();
        }
        else if(!cmd_stop_ && !is_connected_){
            ConnectClient();
        }

        if(is_connected_ && is_subscribed_finish_ && !is_subscribed_success_){
            std::cout << "subscribe topic" << std::endl;
            SubscriberTopic();
        }

        std::this_thread::sleep_for(std::chrono::seconds(3));
    }
}

void AwsMqttClient::ConnectClient()
{
    std::cout << "connect client" << std::endl;
    std::lock_guard<std::mutex> lock(client_mutex_);
    if(is_connected_){
        return;
    }

    if(mqtt5_client_ptr_){
        bool ret =  mqtt5_client_ptr_->Start();
        std::string str_ret = ret ? "success" : "fail";
        std::cout << "start reconnected client result: " << str_ret << std::endl;
    }
}

void AwsMqttClient::DisconnectClient()
{
    std::lock_guard<std::mutex> lock(client_mutex_);
    if(!is_connected_){
        return;
    }
    if(mqtt5_client_ptr_){
        bool ret =  mqtt5_client_ptr_->Stop();
        std::string str_ret = ret ? "success" : "fail";
        std::cout << "stop connected client result: " << ret << std::endl;
    }
}

void AwsMqttClient::SubscriberTopic()
{
    std::cout << "start suberTopic" << std::endl;
    std::lock_guard<std::mutex> locker(client_mutex_);
    auto onSubAck = [&](int error_code, std::shared_ptr<Mqtt5::SubAckPacket> subAck) {
        if (error_code != 0)
        {
            std::cout << "MQTT5 Client Subscription failed with error code:(" << error_code << ")" <<aws_error_str(error_code) << std::endl;
            is_subscribed_success_ = false;
            is_subscribed_finish_ = true;
        }
        if (subAck != nullptr)
        {
            for (Mqtt5::SubAckReasonCode reasonCode : subAck->getReasonCodes())
            {
                if (reasonCode > Mqtt5::SubAckReasonCode::AWS_MQTT5_SARC_UNSPECIFIED_ERROR)
                {
                    std::cout << "MQTT5 Client Subscription failed with server error code: (" << reasonCode << ")" << subAck->getReasonString()->c_str() << std::endl;
                    is_subscribed_success_ = false;
                    is_subscribed_finish_ = true;
                    return;
                }
            }
        }
        std::cout << "MQTT5 Client Subscription success" << std::endl;
        is_subscribed_success_ = true;
        is_subscribed_finish_ = true;
    };

    if(!mqtt5_client_ptr_->Subscribe(mqtt5_suber_topics_, onSubAck)) {
        std::cout << "MQTT5 Client Subscription failed" << std::endl;
        is_subscribed_finish_ = true;
    }
}

bool AwsMqttClient::BuildMqtt()
{
    // 验证参数是否有效
    if(!CheckParamValid()){
        std::cout << "MQTT5 Client CheckParamValid failed" << std::endl;
        return false;
    }

    Aws::Crt::Allocator* allocator = Aws::Crt::ApiAllocator();

    // 创建TLS连接选项
    Io::TlsContextOptions tlsConnectionOptions;
    if(!TlsInit(tlsConnectionOptions, allocator)){
        allocator = nullptr;
        std::cout << "MQTT5 Client TlsContextOptions failed" << std::endl;
        return false;
    }

    // 创建MQTT客户端选项
    Mqtt5::Mqtt5ClientOptions client_options(allocator);
    ConnectionOptionInit(client_options);

    auto tlsContext = Io::TlsContext(tlsConnectionOptions, Io::TlsMode::CLIENT, allocator);
    if (!tlsContext)
    {
        std::cout << "Failed to create TLS context." << std::endl;
        return false;
    }
    client_options.WithPort(8883).WithTlsConnectionOptions(tlsContext.NewConnectionOptions());

    // 创建 MQTT客户端
    {
        std::lock_guard<std::mutex> lock(client_mutex_);
        mqtt5_client_ptr_ = Mqtt5::Mqtt5Client::NewMqtt5Client(client_options, allocator);

        if(mqtt5_client_ptr_ == nullptr){
            std::cout << "Failed to create MQTT client." << std::endl;
            return false;
        }
    }

    return true;
}

bool AwsMqttClient::CheckParamValid()
{
    // 验证
    if(aws_mqtt_config_param_.host.empty()){
        std::cout << "host is empty" << std::endl;
        return false;
    }

    if(access(aws_mqtt_config_param_.cert_file.c_str(), F_OK | R_OK) != 0){
        std::cout << "cert_file is empty or not readable" << std::endl;
        return false;
    }

    if(access(aws_mqtt_config_param_.ca_file.c_str(), F_OK | R_OK) != 0){
        std::cout << "ca_file is empty or not readable" << std::endl;
        return false;
    }

    if(access(aws_mqtt_config_param_.key_file.c_str(), F_OK | R_OK) != 0){
        std::cout << "key_file is empty or not readable" << std::endl;
        return false;
    }

    return true;
}

bool AwsMqttClient::TlsInit(Io::TlsContextOptions& tlsConnectionOptions, Aws::Crt::Allocator* allocator)
{
    // 初始化tls
    tlsConnectionOptions = Io::TlsContextOptions::InitClientWithMtls(aws_mqtt_config_param_.cert_file.c_str(), aws_mqtt_config_param_.key_file.c_str(),allocator);
    if(!tlsConnectionOptions){
        int error_code = tlsConnectionOptions.LastError();
        std::cout << "TLS_CERT_KEY: Failed to setup TLS connection options with error " << error_code << ":" << aws_error_str(error_code) << std::endl;
        return false;
    }

    // tls证书
    if (!tlsConnectionOptions.OverrideDefaultTrustStore(nullptr, aws_mqtt_config_param_.ca_file.c_str()))
    {
        int error_code = tlsConnectionOptions.LastError();
        std::cout << "TLS_CA: Failed to setup TLS connection options with error " << error_code << ":" << aws_error_str(error_code) << std::endl;
        return false;
    }

    return true;
}

inline void AwsMqttClient::ConnectionOptionInit(Mqtt5::Mqtt5ClientOptions& client_options)
{
    client_options.WithHostName(Aws::Crt::String(aws_mqtt_config_param_.host));
    client_options.WithPort(aws_mqtt_config_param_.host_port);
    
    std::shared_ptr<Mqtt5::ConnectPacket> connectOptions_ptr = std::make_shared<Mqtt5::ConnectPacket>();
    connectOptions_ptr->WithClientId(Aws::Crt::String(aws_mqtt_config_param_.sn));

    const Aws::Crt::String topic = Aws::Crt::String(aws_mqtt_config_param_.will_topic);
    ByteBuf will_payload = Aws::Crt::ByteBufFromCString(aws_mqtt_config_param_.will_payload.c_str());
    std::shared_ptr<Mqtt5::PublishPacket> will = std::make_shared<Mqtt5::PublishPacket>(
        topic, ByteCursorFromByteBuf(will_payload), Mqtt5::QOS::AWS_MQTT5_QOS_AT_LEAST_ONCE);

    connectOptions_ptr->WithWill(will);
    connectOptions_ptr->WithWillDelayIntervalSec(1000);

    client_options.WithConnectOptions(connectOptions_ptr);

    //回调注册
    client_options.WithClientConnectionSuccessCallback( [&](const Mqtt5::OnConnectionSuccessEventData &eventData) {
        std::cout << "Mqtt5 Client connection succeed, clientid: " << eventData.negotiatedSettings->getClientId().c_str() << std::endl;
        SetConnected(true);
    });

    client_options.WithClientConnectionFailureCallback([&](const Mqtt5::OnConnectionFailureEventData &eventData) {
        std::cout << "Mqtt5 Client connection failed with error: " << aws_error_str(eventData.errorCode) << std::endl;
        SetConnected(false);
    });

    client_options.WithClientStoppedCallback([&](const Mqtt5::OnStoppedEventData &) {
        std::cout << "Mqtt5 Client stopped." << std::endl;
        SetConnected(false);
    });

   client_options.WithClientAttemptingConnectCallback([](const Mqtt5::OnAttemptingConnectEventData &) {
        std::cout << "Mqtt5 Client attempting connection..." << std::endl;
    });

    client_options.WithClientDisconnectionCallback([&](const Mqtt5::OnDisconnectionEventData &eventData) {
        std::cout << "Mqtt5 Client disconnection with reason: " << aws_error_str(eventData.errorCode) << std::endl;
        SetConnected(false);
    });

    client_options.WithPublishReceivedCallback(
    [&](const Mqtt5::PublishReceivedEventData &eventData) {
        if (eventData.publishPacket == nullptr){
            std::cout << "Mqtt5 Client publish received with null packet." << std::endl;
            return;
        }

        const std::string str_topic = eventData.publishPacket->getTopic().c_str();
        std::string message = std::string((char*)eventData.publishPacket->getPayload().ptr, eventData.publishPacket->getPayload().len);
        std::cout << "Mqtt5 Client publish received with topic: " << str_topic << " and message: " << message << std::endl;

        if(message_callback_){
            message_callback_(str_topic, message);
        }
        
    });

}

}
}