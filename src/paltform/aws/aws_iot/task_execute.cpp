#include "task_execute.h"
#include "aws_iot_define.h"
#include "business_service.h"
#include "connect_status.h"
#include "dev_param_info.h"
#include "ld_log.h"
#include "parse_message.h"
#include "status_manager_service.h"
#include "event_service.h"
#include "date_time.h"
#include <ctime>
#include <future>
namespace Aws {

    namespace Iot {

        TaskExecute::TaskExecute(std::shared_ptr<Net::MqttClient> mqtt_client_ptr) {
            mqtt_client_ptr_ = mqtt_client_ptr;
            protocol_covert_ptr_ = std::make_shared<Protocol::ProtocolCovert>();

            // TODO: 注册MQTT回调
            mqtt_client_ptr_->RegisterConnectionCallback([this](bool isConnected) {
                ConnectedCallBack(isConnected);
            });

            mqtt_client_ptr_->RegisterErrorCodeCallback([this](int code) {
                MqttRecvErrorCode(code);
            });

            mqtt_client_ptr_->RegisterConnectFailedCallback([this](int code) {
                ConnectedFailedCallBack(code);
            });

            mqtt_client_ptr_->RegisterMessageCallback([this](const std::string &topic, const std::string &message) {
                ReceiveAwsMessage(topic, message);
            });

            // TODO: 注册回调
            StatusManagerService::Instance()->RegisterStatusReportCallback(EU_PlatformType::IOT_PLATFORM, [this](nlohmann::json &root_json) {
                PubStatus(root_json);
            });

            // TODO: 初始化定时器，判断APP是否在线
            common_timer_ptr_ = std::make_shared<CommonTimer>([&]() {
                is_app_online_ = false;
                LOGE("====app offline");
                ConnectedStatus::app_active = 0;
            }, 30);
        }

        TaskExecute::~TaskExecute() {
            is_stop_thread_ = true;
        }

        void TaskExecute::ReceiveAwsMessage(const std::string &topic, const std::string &msg) {
            std::string str_cmd;
            std::string json_data;
            auto [bRet, error_msg] = JsonParse::ParseServiceMessageToJson(msg, str_cmd, json_data);
            if (!bRet) {
                LOGE("parse service message failed, topic:[%s] msg:[%s]", topic.c_str(), msg.c_str());
                return;
            }
            LOGD("msg:[%s] str_cmd[%s]:%s", msg.c_str(), str_cmd.c_str(), json_data.c_str());
#if 0
            // 响应
            std::string str_state = JsonParse::ParseReplyStateMessage(str_cmd);
            if(!mqtt_client_ptr_->Publish(PLATFORM_PARAM->ReplyTopic(), str_state))
            {
               LOGE("Reply error. str_state:[%s] topic:[%s]", str_state.c_str(), PLATFORM_PARAM->ReplyTopic().c_str()); 
            }
#endif
            if (str_cmd == "app_state") {
                
                // xcy add. 把上面的注释掉。不回复。
                std::string str_state = JsonParse::ParseReplyStateMessage(str_cmd);
                if(!mqtt_client_ptr_->Publish(PLATFORM_PARAM->ReplyTopic(), str_state))
                {
                LOGE("Reply error. str_state:[%s] topic:[%s]", str_state.c_str(), PLATFORM_PARAM->ReplyTopic().c_str()); 
                }

                is_app_online_ = true;
                ConnectedStatus::app_active = 1;
                common_timer_ptr_->Start(60);
                return;
            }

            auto itor = protocol_map.find(str_cmd);
            if (itor != protocol_map.end()) {
                auto iot_cmd = itor->second;
                LDCtrlCmd::ProtocolAnyType protocol_data;
                bool bRet = protocol_covert_ptr_->CovertToProtocolData(iot_cmd, Protocol::EU_ProtocolCovertType::COVERT_TYPE_JSON,
                                                                       json_data.c_str(), std::strlen(json_data.c_str()), protocol_data);

                if (!bRet) {
                    // 协议转换失败
                    std::string str_state = JsonParse::ParseReplyCodeMessage(str_cmd, 100);
                    mqtt_client_ptr_->Publish(PLATFORM_PARAM->ReplyTopic(), str_state);
                    LOGE("protocol cmd[%s] covert failed", str_cmd.c_str());
                    return;
                }

                // 执行
                auto exec_func = [&](auto &&arg) {
                    
                    int ret = 0;
                    // 耗时任务
                    if (str_cmd == "voice_set" || str_cmd == "ota_start") {
                        if (working_ctrl_lst_.find(str_cmd) == working_ctrl_lst_.end()) {
                            working_ctrl_lst_.insert(str_cmd);

                            auto protocol_data = arg;
                            std::thread([this, str_cmd, protocol_data]() {
                                BusinessService::Instance()->exec_handle(protocol_data);

                                auto itor = working_ctrl_lst_.find(str_cmd);
                                if (working_ctrl_lst_.find(str_cmd) != working_ctrl_lst_.end()) {
                                    working_ctrl_lst_.erase(itor);
                                }
                            }).detach();
                        } else {
                            ret = 100;
                        }
                    } else {
                        ret = BusinessService::Instance()->exec_handle(arg);
                    }
                    //std::string str_state = JsonParse::ParseReplyCodeMessage(str_cmd, ret);
                    std::string str_state = JsonParse::ParseReplyStateMessage(str_cmd, ret);
                    auto bret = mqtt_client_ptr_->Publish(PLATFORM_PARAM->ReplyTopic(), str_state);
                    LOGD("publish end str_state:[%s] str_cmd:[%s] ReplyTopic:[%s] exec_handle_ret:%d PublishRet:%d", 
                        str_state.c_str(), str_cmd.c_str(), PLATFORM_PARAM->ReplyTopic().c_str(), ret, bret);
                    
                };

                std::visit(exec_func, protocol_data);
            }

            return;
        }

        void TaskExecute::ConnectedCallBack(bool connected) {
            if (!connected) {
                ConnectedStatus::app_active = 0;
            }
            else{                
                EventBusService::Instance()->SendEvent(EV_AWS_IOT_CONNECT_SUCCEED); // 发送成功事件 
            }
            ConnectedStatus::iot_state = connected ? 1 : 0;
            LOGI("mqtt connected status: %s", connected ? "true" : "false");
        }

        // TODO. 还需要做超时三次则重连。
        void TaskExecute::MqttRecvErrorCode(int code) {
            switch (code) {
            case AWS_ERROR_MQTT_TIMEOUT:
            case AWS_ERROR_MQTT5_CONNACK_TIMEOUT:
            case AWS_ERROR_MQTT5_PING_RESPONSE_TIMEOUT: {
                EventBusService::Instance()->SendEvent(EV_AWS_IOT_PUBLISH_TIMEOUT);
                MqttTimeout();
                break;
            }
            default: {
                if (code != AWS_ERROR_MQTT5_USER_REQUESTED_STOP) {
                    EventBusService::Instance()->SendEvent(EV_AWS_IOT_PUBLISH_TIMEOUT);
                    MqttTimeout();
                }
                break;
            }
            }
        }

        void TaskExecute::MqttTimeout()
        {
            static int timeoutCount = 0;
            LOGE("MqttTimeout: timeoutCount:%d", timeoutCount);
            if (++timeoutCount > 3) {
                timeoutCount = 0;
                if (mqtt_client_ptr_) 
                {
                    mqtt_client_ptr_->Stop();
                    SleepMs(500);
                    mqtt_client_ptr_->Start();
                }
            } 
        }

        void TaskExecute::ConnectedFailedCallBack(int code)
        {
            LOGE("ConnectedFailedCallBack code:%d", code);
            EventBusService::Instance()->SendEvent(EV_AWS_IOT_CONNECT_FAIL);
        }

        void TaskExecute::PubStatus(nlohmann::json &root_json) {
            if (mqtt_client_ptr_) {
                std::string str_state = JsonParse::ParseUpdateStatusMessage(root_json);
                if(root_json.contains("fw_version")){  // 包含这个才输出log。有个只有三个字段的消息，发送频繁。
                    LOGD("publish status: %s", root_json.dump(4).c_str());
                }
                //LOGD("publish status: %s", root_json.dump(4).c_str());
                mqtt_client_ptr_->Publish(PLATFORM_PARAM->PropertyTopic(), str_state);
            }
        }

    } // namespace Iot
} // namespace Aws