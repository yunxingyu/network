#include "aws_mqtt_client.h"
#include "ld_log.h"

using namespace Aws::Crt; 

struct AwsMqttClient::Impl
{
private:

    AwsMqttConfigParm aws_param_;
    std::vector<Aws::Crt::String> suber_topic_ls_;

    suberCallbackFun suber_callback_;
    connectCallbackFun connect_callback_;

    ApiHandle apiHandle;
    std::shared_ptr<Mqtt5::ConnectPacket> connectOptions_    {nullptr}; 
    std::shared_ptr<Aws::Crt::Mqtt5::Mqtt5Client> client_    {nullptr};
    std::shared_ptr<Mqtt5::SubscribePacket> subPacket_       {nullptr};

    std::promise<bool> connectionPromise;
    std::promise<void> stoppedPromise;
    std::promise<void> disconnectPromise;
    std::shared_future<bool> connection_future;
    std::shared_future<void> disconnect_future;

    bool is_connected_          {false};
    bool cmd_stop_              {false};
    bool stop_reconnedted       {false};
    std::mutex  mqtt_mutex_;
    std::mutex  mqtt_connected_mutex_;
    bool is_init_connected {false};

public:
    explicit Impl(AwsMqttConfigParm& aws_param, std::vector<Aws::Crt::String>& suber_topic_ls) : aws_param_(aws_param), suber_topic_ls_(suber_topic_ls){
        ClientBuild();
    }

    ~Impl()
    {
        stop_reconnedted = true;
        client_->Stop();
    }

    void RegisterSuberCallBack(suberCallbackFun& suber_callback){
        suber_callback_ = std::move(suber_callback);
    }

    void RegisterConnectCallBack(connectCallbackFun& connect_callback)
    {
        connect_callback_ = std::move(connect_callback);
    }

    void ConnetMqtt()
    {
       std::thread(&Impl::reconnectThread, this).detach();
    }

    void Start(){
        LOGI("start client... \n");
        cmd_stop_ = false;
    }

    void Stop()
    {
        LOGI("stop client... \n");
        cmd_stop_ = true;
    }

    bool PublishMsg(Aws::Crt::String& topic, Aws::Crt::String& message, Mqtt5::QOS qos = Mqtt5::QOS::AWS_MQTT5_QOS_AT_LEAST_ONCE)
    {
        // LOGD("Publish topic %s", topic.c_str());
        if(client_){
            ByteCursor payload = ByteCursorFromString(message);
            std::shared_ptr<Mqtt5::PublishPacket> publish = std::make_shared<Mqtt5::PublishPacket>(
                topic, payload, qos);
            
            auto onPublishComplete = [](int, std::shared_ptr<Aws::Crt::Mqtt5::PublishResult> result) {
                if (!result->wasSuccessful()) {
                    LOGE("Publish failed with error_code: %d", result->getErrorCode());
                }
                else if (result != nullptr)  {

                    std::shared_ptr<Mqtt5::PubAckPacket> puback =
                        std::dynamic_pointer_cast<Mqtt5::PubAckPacket>(result->getAck());
                    if (puback->getReasonCode() != 0) {
                        LOGE("PubACK reason code: %d : %s\n",
                            puback->getReasonCode(),
                            puback->getReasonString()->c_str());
                    }else{
                        LOGD("Publish successs\n");
                    }
                };
            };

            {
                std::lock_guard<std::mutex> locker(mqtt_mutex_);
                if(client_ == nullptr && !is_connected_){
                    return false;
                }
                if (!client_->Publish(publish, onPublishComplete))
                {
                    return false;
                }
            }
        }else {
            LOGE("mqtt_client is null \n");
            return false;
        }

        return false;
    }

private:
    void ClientBuild()
    {
        Aws::Iot::Mqtt5ClientBuilder *builder = Aws::Iot::Mqtt5ClientBuilder::NewMqtt5ClientBuilderWithMtlsFromPath(
            aws_param_.host_curl, aws_param_.cert_path.c_str(), aws_param_.key_path.c_str());
        builder->WithCertificateAuthority(aws_param_.ca_path.c_str());

        // Check if the builder setup correctly.
        if (builder == nullptr)
        {
            LOGE("Failed to setup mqtt5 client builder with error code %d: %s", LastError(), ErrorDebugString(LastError()));
            return;
        }

        Aws::Crt::String input_clientId = "24217HGE001A002000123";
        connectOptions_ = std::make_shared<Mqtt5::ConnectPacket>();
        connectOptions_->WithClientId(input_clientId);
        builder->WithConnectOptions(connectOptions_);
        builder->WithPort(static_cast<uint32_t>(aws_param_.host_port));

        //回调注册
        connection_future = connectionPromise.get_future().share();
        builder->WithClientConnectionSuccessCallback( [&](const Mqtt5::OnConnectionSuccessEventData &eventData) {
            LOGI("Mqtt5 Client connection succeed, clientid: %s.\n",eventData.negotiatedSettings->getClientId().c_str());
            if(connect_callback_){
                connect_callback_(true);
            }
            is_connected_ = true;
            connectionPromise.set_value(true);
        });

        builder->WithClientConnectionFailureCallback([&](const Mqtt5::OnConnectionFailureEventData &eventData) {
            LOGE("Mqtt5 Client connection failed with error: %s.\n", aws_error_debug_str(eventData.errorCode));
             if(connect_callback_){
                connect_callback_(false);
            }
            is_connected_ = false;
            connectionPromise.set_value(false);
        });

        builder->WithClientStoppedCallback([&](const Mqtt5::OnStoppedEventData &) {
            LOGE("Mqtt5 Client stopped.\n");
            is_connected_ = false;
            stoppedPromise.set_value();
        });

        builder->WithClientAttemptingConnectCallback([](const Mqtt5::OnAttemptingConnectEventData &) {
            LOGE("Mqtt5 Client attempting connection...\n");
        });

        disconnect_future = disconnectPromise.get_future().share();
        builder->WithClientDisconnectionCallback([&](const Mqtt5::OnDisconnectionEventData &eventData) {
            LOGE("Mqtt5 Client disconnection with reason: %s.\n", aws_error_debug_str(eventData.errorCode));
             if(connect_callback_){
                connect_callback_(false);
            }
            is_connected_ = false;
            disconnectPromise.set_value();
        });

        builder->WithPublishReceivedCallback(
        [&](const Mqtt5::PublishReceivedEventData &eventData) {
            LOGI("............ttttt");
            if (eventData.publishPacket == nullptr){
                LOGE("reciver packed is null");
                return;
            }

            const std::string str_topic = eventData.publishPacket->getTopic().c_str();
            std::string message = std::string((char*)eventData.publishPacket->getPayload().ptr, eventData.publishPacket->getPayload().len);
            LOGE("reciver messsage %s", message.c_str());
            if(suber_callback_){
                LOGE("00000000");
                suber_callback_(str_topic, message);
            }
        });

        //订阅topic包装
        subPacket_ = std::make_shared<Mqtt5::SubscribePacket>();
        int suber_ls_count = suber_topic_ls_.size();
        if(suber_ls_count > 0){
            for(int i = 0; i < suber_ls_count; i++){
                Mqtt5::Subscription sub1(suber_topic_ls_[i], Mqtt5::QOS::AWS_MQTT5_QOS_AT_LEAST_ONCE);
                LOGI("SUBER TOPIC %s", suber_topic_ls_[i].c_str());
                sub1.WithNoLocal(true);
                subPacket_->WithSubscription(std::move(sub1));
            }
        }
        
        client_ = builder->Build();
        if(client_ == nullptr){
            LOGE("mqtt client is null \n");
        }

        delete builder;
    }

    bool reconnect()
    {
        std::lock_guard<std::mutex> locker(mqtt_mutex_);
        if(is_connected_){
            return true;
        }
        if(client_->Start()){
            LOGI("start reconnetced client... \n");
            if(!connection_future.valid()){
                 LOGE("connection_future is  invaild\n");
                 return false;
            }
            try {
                if (connection_future.get() == false)
                {
                    std::promise<bool> p1;
                    connectionPromise = std::move(p1);
                    return false;
                }
                std::promise<bool> p1;
                connectionPromise = std::move(p1);
            } catch (...) {
                std::promise<bool> p1;
                connectionPromise = std::move(p1);
                return false;
            }

            std::promise<bool> subscribeSuccess;
            auto onSubAck = [&](int error_code, std::shared_ptr<Mqtt5::SubAckPacket> suback) {
                if (error_code != 0)
                {
                    LOGE("MQTT5 Client Subscription failed with error code: (%d)%s\n", error_code, aws_error_debug_str(error_code));
                    subscribeSuccess.set_value(false);
                }
                if (suback != nullptr)
                {
                    for (Mqtt5::SubAckReasonCode reasonCode : suback->getReasonCodes())
                    {
                        if (reasonCode > Mqtt5::SubAckReasonCode::AWS_MQTT5_SARC_UNSPECIFIED_ERROR)
                        {
                            LOGE("MQTT5 Client Subscription failed with server error code: (%d)%s\n", reasonCode, suback->getReasonString()->c_str());
                            subscribeSuccess.set_value(false);
                            return;
                        }
                    }
                }
                subscribeSuccess.set_value(true);
            };

            if(client_->Subscribe(subPacket_, onSubAck)) {
                if (subscribeSuccess.get_future().get() == true) {
                    LOGI("Subscription Success. \n");
                }
                else {
                    LOGE("Subscription fail. \n");
                    client_->Stop();
                    return false;
                }
            }
        }else {
            LOGE("start connetced client fail. \n");
            return false;
        }
        return true;
    }

    void reconnectThread()
    {
        LOGI("START RECONNECTED THREAD... \n");
        if(client_ == nullptr){
            LOGE("reconnectThread client is null \n");
            return;
        }

        while (!stop_reconnedted)
        {   
            if(cmd_stop_ && is_connected_){
                disconnnected();
            }
            else if(!is_connected_ && !cmd_stop_){
                reconnect();
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(3000));
        }
    }

    void disconnnected()
    {
        std::lock_guard<std::mutex> locker(mqtt_mutex_);
        if(!is_connected_){
            return;
        }
        if(client_->Stop()){
            LOGI("start disconnetced client... \n");
            if(!disconnect_future.valid()){
                 LOGE("disconnect_future is  invaild\n");
            }
            try {
                disconnect_future.get();
                std::promise<void> p1;
                disconnectPromise = std::move(p1);
            } catch (...) {
                std::promise<void> p1;
                disconnectPromise = std::move(p1);
                return;
            }
        }
    }

};

AwsMqttClient::AwsMqttClient(AwsMqttConfigParm& aws_param, std::vector<Aws::Crt::String>& suber_topic_ls) : impl_(std::make_shared<Impl>(aws_param, suber_topic_ls))
{

}

void AwsMqttClient::RegisterSuberCallBack(suberCallbackFun& suber_callback)
{
    if(impl_){
        impl_->RegisterSuberCallBack(suber_callback);
    }
}

void AwsMqttClient::RegisterConnectCallBack(connectCallbackFun& connect_callback)
{
    if(impl_){
        impl_->RegisterConnectCallBack(connect_callback);
    }
}


void AwsMqttClient::StartReconneted(){
    if(impl_){
        impl_->ConnetMqtt();
    }
}

void AwsMqttClient::Start()
{
    if(impl_){
        impl_->Start();
    }
}

void AwsMqttClient::Stop()
{
    if(impl_){
        impl_->Stop();
    }
}

bool AwsMqttClient::Publish(const std::string& topic, const std::string& message)
{
    Aws::Crt::String pay_msg = Aws::Crt::String(message.c_str());
    Aws::Crt::String crt_topic = Aws::Crt::String(topic.c_str());
    if(impl_){
        return impl_->PublishMsg(crt_topic, pay_msg);
    }
    return false;
}