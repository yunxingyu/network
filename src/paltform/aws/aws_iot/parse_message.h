#pragma once

/**
 * @file parse_message.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 协议解析
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <chrono>
#include <nlohmann/json.hpp>
#include <string>
#include <tuple>
#include "aws_iot_define.h"
#include "ld_log.h"
#include "platform_param.h"

namespace Aws {

    namespace Iot {

        namespace JsonParse {

            /**
             * @brief 原始AWS协议提取有效数据
             * @param message
             * @param userId
             * @param cmd
             * @param data_json
             * @return std::tuple<int, std::string>
             */
            std::tuple<int, std::string> ParseServiceMessageToJson(const std::string &topic, const std::string &message, std::string &cmd, std::string &data_json) {
                if (topic == PLATFORM_PARAM->DocumentsTopic()) {
                    try {
                        nlohmann::json message_json = nlohmann::json::parse(message);
                        nlohmann::json desired_json = message_json["previous"]["state"]["desired"];
                        if (desired_json.contains("silent_ota")) {
                            data_json = desired_json["silent_ota"].dump();
                            cmd = "silent_ota";
                            LOGW("cmd:%s, data_json:%s\n", cmd.c_str(), data_json.c_str());
                        } else if (desired_json.contains("ctl_rtk_base")) {
                            data_json = desired_json["ctl_rtk_base"].dump();
                            cmd = "ctl_rtk_base";
                            LOGW("cmd:%s, data_json:%s\n", cmd.c_str(), data_json.c_str());
                        } else {
                            LOGW("there is no silent_ota or ctl_rtk_base");
                        }
                        return std::make_tuple(0, "");
                    } catch (...) {
                        return std::make_tuple(-1, "parse message failed");
                    }
                }

                try {
                    nlohmann::json message_json = nlohmann::json::parse(message);
                    cmd = message_json["state"]["desired"]["cmd"].get<std::string>();
                    data_json = message_json["state"]["desired"]["data"].dump();
                    // printf("cmd:%s, data_json:%s\n", cmd.c_str(), data_json.c_str());
                    return std::make_tuple(0, "");
                } catch (...) {
                    try {
                        nlohmann::json message_json = nlohmann::json::parse(message);
                        if (message_json.contains("state") && message_json["state"].contains("desired") && message_json["state"]["desired"].contains("req_data")) {
                            return std::make_tuple(1, "no need handle");
                        }
                        if (message_json.contains("state") && message_json["state"].contains("reported")) {
                            return std::make_tuple(1, "no need handle");
                        }
                    } catch(...) {
                        return std::make_tuple(-1, "parse message failed");
                    }
                    
                    return std::make_tuple(-1, "parse message failed");
                }
            }

            /**
             * @brief 响应内容封装
             * @param cmd
             * @param code
             * @return std::string
             */
            std::string ParseReplyCodeMessage(const std::string &cmd, int code) {
                nlohmann::json root_json;
                root_json = {{"state", {{"reported", {{"cmd", cmd}, {"code", code}}}}}};
                return root_json.dump();
            }

            std::string ParseReplyCodeMessage(const std::string &cmd, int code, const std::string &data) {
                nlohmann::json root_json;
                root_json = {{"state", {{"reported", {{"cmd", cmd}, {"code", code}, {"data", data}}}}}};
                return root_json.dump();
            }

            /**
             * @brief 回复内容封装
             * @param cmd
             * @return std::string
             */
            std::string ParseReplyStateMessage(const std::string &cmd) {
                nlohmann::json root_json;
                root_json = {{"state", {{"reported", {{"cmd", cmd}, {"state", 1}}}}}};
                return root_json.dump();
            }

            std::string ParseReplyStateMessage(const std::string &cmd, int code) {
                nlohmann::json root_json;
                root_json = {{"state", {{"reported", {{"cmd", cmd}, {"state", code}}}}}};
                return root_json.dump();
            }

            std::string ParseUpdateStatusMessage(nlohmann::json &status_json) {
                nlohmann::json root_json;
                root_json = {{"state", {{"reported", status_json}}}};
                return root_json.dump();
            }

        }
    }
}