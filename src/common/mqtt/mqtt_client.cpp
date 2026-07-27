#include "mqtt_client.h"
#include "machine_info.h"
extern "C" {
#include <aws/common/error.h>
#include <stdio.h>
#include <unistd.h>
}
#include "ld_log.h"
#include "date_time.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using namespace Aws::Crt;

#define SEND_MSG_TIMEOUT    30000       // 发送消息超时时间

namespace Net {

    MqttClient::MqttClient() : aws_mqtt_config_param_{} {
        g_allocator_ = Aws::Crt::DefaultAllocator();
        aws_mqtt_library_init(g_allocator_);
    }

    MqttClient::~MqttClient() {
        stop_reconnect_thread_ = true;
        is_reconnect_thread_running_ = false;
        DisconnectClient();

        g_allocator_ = nullptr;
        aws_mqtt_library_clean_up();
    }

    bool MqttClient::OnInit(const MqttConfigParam& aws_param) {
        aws_mqtt_config_param_ = aws_param;

        mqtt5_suber_topics_ = std::make_shared<Mqtt5::SubscribePacket>();
        int suber_count = aws_mqtt_config_param_.suber_topics.size();
        if (suber_count > 0) {
            for (int i = 0; i < suber_count; i++) {
                Aws::Crt::String suber_topic = Aws::Crt::String(aws_mqtt_config_param_.suber_topics[i]);
                Mqtt5::Subscription sub_option(suber_topic, Mqtt5::QOS::AWS_MQTT5_QOS_AT_LEAST_ONCE);
                sub_option.WithNoLocal(true);
                mqtt5_suber_topics_->WithSubscription(std::move(sub_option));
            }
        }

        if (!BuildMqtt()) {
            LOGE("mqtt client BuildMqtt failed");
            return false;
        }

        if (is_reconnect_thread_running_ == false) {
            is_reconnect_thread_running_ = true;
            std::thread(&MqttClient::ReconnectThread, this).detach();
        }

        return true;
    }

    bool MqttClient::Publish(const std::string &topic, const std::string &payload) {
        if (send_msg_ms_ == 0) {
            send_msg_ms_ = GetSystemTickMs();
        }

        Aws::Crt::String topic_msg = Aws::Crt::String(payload);
        Aws::Crt::String topic_crt = Aws::Crt::String(topic);
        ByteCursor payload_crt = ByteCursorFromString(topic_msg);
        std::shared_ptr<Mqtt5::PublishPacket> publish = std::make_shared<Mqtt5::PublishPacket>(
            topic_crt, payload_crt, Mqtt5::QOS::AWS_MQTT5_QOS_AT_LEAST_ONCE);

        auto onPublishComplete = [this, topic, payload](int, std::shared_ptr<Aws::Crt::Mqtt5::PublishResult> result) {
            if (result->wasSuccessful() == false) {
                LOGE("Publish failed with error_code:%d[%s]", result->getErrorCode(), aws_error_str(result->getErrorCode()));
                int error_code = result->getErrorCode();
                if (error_callback_) {
                    error_callback_(error_code);
                }
            } else if (result != nullptr) {
                std::shared_ptr<Mqtt5::PubAckPacket> pubAck = std::dynamic_pointer_cast<Mqtt5::PubAckPacket>(result->getAck());
                if (pubAck->getReasonCode() != 0) {
                    LOGE("PubACK reason code: %d : %s\n", pubAck->getReasonCode(), pubAck->getReasonString()->c_str());
                } else {
                    LOGD("Publish successs %s", payload.c_str());
                    publish_success_ms_ = GetSystemTickMs();
                    if (topic == aws_mqtt_config_param_.will_topic) {
                        need_send_will_ = false;
                    }
                }
            }
        };

        {
            std::lock_guard<std::mutex> locker(client_mutex_);
            if (mqtt5_client_ptr_ == nullptr || !is_connected_) {
                return false;
            }
            if (!mqtt5_client_ptr_->Publish(publish, onPublishComplete)) {
                LOGE("Publish failed for send cmd fail");
                return false;
            }
        }

        return true;
    }

    void MqttClient::Start() {
        LOGI("Start ...");
        cmd_stop_ = false;
    }

    void MqttClient::Stop() {
        LOGI("Stop ...");
        cmd_stop_ = true;
    }

    bool MqttClient::Reset(const std::string &host) {
        LOGI("Reset mqtt client");
        if (aws_mqtt_config_param_.host == host) {
            std::cout << "Same host, no need to reset" << std::endl;
            return true;
        }

        {
            std::lock_guard<std::mutex> lock(client_mutex_);
            if (mqtt5_client_ptr_) {
                mqtt5_client_ptr_.reset();
                mqtt5_client_ptr_ = nullptr;
            }
        }

        SetConnected(false);
        aws_mqtt_config_param_.host = host;

        if (!BuildMqtt()) {
            LOGE("mqtt client BuildMqtt failed");
            return false;
        }
        Start();
        return true;
    }

    void MqttClient::ReconnectThread() {
        LOGI("ReconnectThread start");
        while (is_reconnect_thread_running_) {
            if (need_send_will_) {
                // 连上iot平台后need_send_will_置为true，发送一次遗嘱消息；发送失败后每隔十秒发一次，发送成功将need_send_will_置为false
                if (will_send_time_ms_ == 0 || (will_send_time_ms_ + 10000) < GetSystemTickMs()) {
                    will_send_time_ms_ = GetSystemTickMs();
                    std::string will_payload = "{\"state\":{\"reported\":{\"online\":{\"value\":1,\"time\":" + std::to_string(GetSystemTickMs()) + "}}}}";
                    LOGI("ReconnectThread send will msg: %s", will_payload.c_str());
                    Publish(aws_mqtt_config_param_.will_topic, will_payload);
                }
            }

            if (mqtt5_client_ptr_ == nullptr) {
                LOGE("mqtt5_client_ptr_ is null");
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }

            if (cmd_stop_) {
                DisconnectClient();
            } else if (!cmd_stop_ && !is_connected_) {
                ConnectClient();
            }

            if (is_connected_ && !is_subscribed_success_ && is_suber_finish_ == false) {
                is_suber_finish_ = SubscriberTopic();
            }

            if (send_msg_ms_ != 0) {
                if (send_msg_ms_ + SEND_MSG_TIMEOUT > GetSystemTickMs()) {
                    if (send_msg_ms_ + SEND_MSG_TIMEOUT > publish_success_ms_) {
                        send_msg_ms_ = 0;
                    }
                } else {
                    // TODO:超时，重启服务
                    send_msg_ms_ = 0;
                    LOGD("reboot mqtt");
                    DisconnectClient();
                    SleepMs(500);
                    ConnectClient();
                }
            }
            if (publish_success_ms_ != 0) {
                publish_success_ms_ = 0;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    }

    void MqttClient::ConnectClient() {
        LOGI("connect client. is_connected_:%d", (int)is_connected_);
        std::lock_guard<std::mutex> lock(client_mutex_);
        if (is_connected_) {
            return;
        }

        if (mqtt5_client_ptr_) {
            bool ret = mqtt5_client_ptr_->Start();
            std::string str_ret = ret ? "success" : "fail";
            LOGD("start reconnected client result: %s", str_ret.c_str());
        }
    }

    void MqttClient::DisconnectClient() {
        // LOGI("disconnect client. is_connected_:%d", (int)is_connected_);
        std::lock_guard<std::mutex> lock(client_mutex_);
        if (!is_connected_) {
            return;
        }
        if (mqtt5_client_ptr_) {
            bool ret = mqtt5_client_ptr_->Stop();
            LOGI("disconnect client. ret:%d", ret);
            std::string str_ret = ret ? "success" : "fail";
            std::cout << "stop connected client result: " << ret << std::endl;
        }
    }

    bool MqttClient::SubscriberTopic() {
        std::lock_guard<std::mutex> locker(client_mutex_);
        auto onSubAck = [&](int error_code, std::shared_ptr<Mqtt5::SubAckPacket> subAck) {
            if (error_code != 0) {
                LOGE("MQTT5 Client Subscription failed with error code:(%d) %s", error_code, aws_error_str(error_code));
                is_subscribed_success_ = false;
            }
            if (subAck != nullptr) {
                for (Mqtt5::SubAckReasonCode reasonCode : subAck->getReasonCodes()) {
                    if (reasonCode > Mqtt5::SubAckReasonCode::AWS_MQTT5_SARC_UNSPECIFIED_ERROR) {
                        // Reason String 在 MQTT5 里是可选属性，服务端拒绝订阅时不一定带；
                        // getReasonString() 返回 Optional<String>，为空时直接 ->c_str() 会空指针解引用。
                        const auto &reasonStr = subAck->getReasonString();
                        if (reasonStr.has_value()) {
                            LOGE("MQTT5 Client Subscription failed with server error code: (%d) %s", reasonCode, reasonStr->c_str());
                        } else {
                            LOGE("MQTT5 Client Subscription failed with server error code: (%d) (no reason string)", reasonCode);
                        }
                        is_subscribed_success_ = false;
                        return;
                    }
                }
            }
            LOGI("MQTT5 Client Subscription success");
            is_subscribed_success_ = true;

            if (subscribe_callback_ && is_subscribed_success_) {
                LOGW("subscribe_callback_");
                subscribe_callback_(is_subscribed_success_);
            }
        };

        if (!mqtt5_client_ptr_->Subscribe(mqtt5_suber_topics_, onSubAck)) {
            LOGE("MQTT5 Client Subscription failed");
            return false;
        }
        return true;
    }

    bool MqttClient::BuildMqtt() {
        // 验证参数是否有效
        if (!CheckParamValid()) {
            LOGE("MQTT5 Client CheckParamValid failed");
            return false;
        }

        Aws::Crt::Allocator *allocator = Aws::Crt::ApiAllocator();

        // 创建TLS连接选项
        Io::TlsContextOptions tlsConnectionOptions;
        if (!TlsInit(tlsConnectionOptions, allocator)) {
            allocator = nullptr;
            LOGE("MQTT5 Client TlsContextOptions failed");
            return false;
        }

        // 创建MQTT客户端选项
        Mqtt5::Mqtt5ClientOptions client_options(allocator);
        ConnectionOptionInit(client_options);

        auto tlsContext = Io::TlsContext(tlsConnectionOptions, Io::TlsMode::CLIENT, allocator);
        if (!tlsContext) {
            LOGE("Failed to create TLS context");
            return false;
        }
        client_options.WithTlsConnectionOptions(tlsContext.NewConnectionOptions());

        // 创建 MQTT客户端
        {
            std::lock_guard<std::mutex> lock(client_mutex_);
            mqtt5_client_ptr_ = Mqtt5::Mqtt5Client::NewMqtt5Client(client_options, allocator);

            if (mqtt5_client_ptr_ == nullptr) {
                LOGE("Failed to create MQTT client");
                return false;
            }
        }

        return true;
    }

    bool MqttClient::CheckParamValid() {
        // 验证
        if (aws_mqtt_config_param_.host.empty()) {
            LOGE("host is empty");
            return false;
        }

        if (access(aws_mqtt_config_param_.cert_file.c_str(), F_OK | R_OK) != 0) {
            LOGE("cert_file is empty or not readable");
            return false;
        }

        if (access(aws_mqtt_config_param_.ca_file.c_str(), F_OK | R_OK) != 0) {
            LOGE("ca_file is empty or not readable");
            return false;
        }

        if (access(aws_mqtt_config_param_.key_file.c_str(), F_OK | R_OK) != 0) {
            LOGE("key_file is empty or not readable");
            return false;
        }

        return true;
    }

    bool MqttClient::TlsInit(Io::TlsContextOptions &tlsConnectionOptions, Aws::Crt::Allocator *allocator) {
        // 初始化tls
        tlsConnectionOptions = Io::TlsContextOptions::InitClientWithMtls(aws_mqtt_config_param_.cert_file.c_str(), aws_mqtt_config_param_.key_file.c_str(), allocator);
        if (!tlsConnectionOptions) {
            int error_code = tlsConnectionOptions.LastError();
            LOGE("TLS_CERT_KEY: Failed to setup TLS connection options with error %d:%s", error_code, aws_error_str(error_code));
            return false;
        }

        // tls证书
        if (!tlsConnectionOptions.OverrideDefaultTrustStore(nullptr, aws_mqtt_config_param_.ca_file.c_str())) {
            int error_code = tlsConnectionOptions.LastError();
            LOGE("TLS_CA: Failed to setup TLS connection options with error %d:%s", error_code, aws_error_str(error_code));
            return false;
        }

        // 设置最小 TLS 版本为 1.3，将使用 "AWS-CRT-SDK-TLSv1.3-2023" 策略
        // 该策略仅支持 TLS 1.3，优先使用 AES-128-GCM (TLS_AES_128_GCM_SHA256)
        // 注意：如果服务器不支持 TLS 1.3，连接将失败
        tlsConnectionOptions.SetMinimumTlsVersion(AWS_IO_TLSv1_2);
        // 设置密码套件偏好：使用系统默认策略
        // TLS 1.3 策略包含的 cipher suite（按优先级）：
        // 1. TLS_AES_128_GCM_SHA256 (最高优先级，AES-128-GCM)
        // 2. TLS_AES_256_GCM_SHA384
        // 3. TLS_CHACHA20_POLY1305_SHA256
        tlsConnectionOptions.SetTlsCipherPreference(AWS_IO_TLS_CIPHER_PREF_SYSTEM_DEFAULT);
        return true;
    }

    inline void MqttClient::ConnectionOptionInit(Mqtt5::Mqtt5ClientOptions &client_options) {
        client_options.WithHostName(Aws::Crt::String(aws_mqtt_config_param_.host));
        client_options.WithPort(aws_mqtt_config_param_.host_port);
        /**MQTT 无数据时会发送Ping码去确认通信 
         * PingTimeoutMs: 发送PINGREQ后等待PINGRESP响应的超时时间(毫秒)
         * 设置为5秒，给网络和服务器足够的响应时间，避免因网络延迟导致的频繁断连，断连报错[Remote endpoint did not respond to a PINGREQ before timeout exceeded]
         * 注意：此值必须小于KeepAliveIntervalSec的值 */
        client_options.WithPingTimeoutMs(5000);

        std::shared_ptr<Mqtt5::ConnectPacket> connectOptions_ptr = std::make_shared<Mqtt5::ConnectPacket>();
        connectOptions_ptr->WithClientId(Aws::Crt::String(aws_mqtt_config_param_.sn));
        /**Mqtt 无数据通信最大保持时间，超过会断开连接 
         * KeepAliveIntervalSec: 客户端发送PINGREQ的最大时间间隔(秒)
         * 如果在这个时间内没有发送任何数据包，客户端会自动发送PINGREQ来保持连接
         * 服务器端也会用这个值来判断客户端是否还活着，如果超过这个时间没有收到任何数据包，
         * 服务器会断开连接并触发遗嘱消息
         * 设置为30秒，可以在快速检测离线(触发遗嘱)和减少网络负载之间取得平衡
         * 注意：此值必须大于PingTimeoutMs的值 */
        connectOptions_ptr->WithKeepAliveIntervalSec(30);

        const Aws::Crt::String topic = Aws::Crt::String(aws_mqtt_config_param_.will_topic);
        ByteBuf will_payload = Aws::Crt::ByteBufFromCString(aws_mqtt_config_param_.will_payload.c_str());
        std::shared_ptr<Mqtt5::PublishPacket> will = std::make_shared<Mqtt5::PublishPacket>(
            topic, ByteCursorFromByteBuf(will_payload), Mqtt5::QOS::AWS_MQTT5_QOS_AT_LEAST_ONCE);

        connectOptions_ptr->WithWill(will);
        connectOptions_ptr->WithWillDelayIntervalSec(1000);

        client_options.WithConnectOptions(connectOptions_ptr);

        // 回调注册
        client_options.WithClientConnectionSuccessCallback([&](const Mqtt5::OnConnectionSuccessEventData &eventData) {
            LOGI("Mqtt5 Client connection succeed, clientid: %s", eventData.negotiatedSettings->getClientId().c_str());
            SetConnected(true);
            is_connect_first_msg_ = true;
            need_send_will_ = true;
            will_send_time_ms_ = 0;
        });

        client_options.WithClientConnectionFailureCallback([&](const Mqtt5::OnConnectionFailureEventData &eventData) {
            LOGE("Mqtt5 Client connection failed with error: %s", aws_error_str(eventData.errorCode));
            SetConnected(false);
            if (connect_failed_) {
                connect_failed_(eventData.errorCode);
            }
        });

        client_options.WithClientStoppedCallback([&](const Mqtt5::OnStoppedEventData &) {
            LOGI("Mqtt5 Client stopped.");
            SetConnected(false);
        });

        client_options.WithClientAttemptingConnectCallback([](const Mqtt5::OnAttemptingConnectEventData &) {
            LOGI("Mqtt5 Client attempting connection...");
        });

        client_options.WithClientDisconnectionCallback([&](const Mqtt5::OnDisconnectionEventData &eventData) {
            LOGI("Mqtt5 Client disconnection with reason: %s", aws_error_str(eventData.errorCode));
            SetConnected(false);
        });

        client_options.WithPublishReceivedCallback([&](const Mqtt5::PublishReceivedEventData &eventData) {
            if (eventData.publishPacket == nullptr) {
                LOGE("Mqtt5 Client publish received with null packet.");
                return;
            }

            const std::string str_topic = eventData.publishPacket->getTopic().c_str();
            std::string message = std::string((char *)eventData.publishPacket->getPayload().ptr, eventData.publishPacket->getPayload().len);
            // LOGD("Mqtt5 received message: %s", message.c_str());
            if (message_callback_) {
                if (str_topic == "$aws/things/" + MachineInfo::dev_sn + "/shadow/name/service/update/documents") {
                    if (is_connect_first_msg_) {
                        is_connect_first_msg_ = false;
                        message_callback_(str_topic, message);
                    }
                } else {
                    message_callback_(str_topic, message);
                }
            }
        });
    }

}