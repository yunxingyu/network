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
#include <vector>
#include "aws_iot_define.h"
#include "ld_log.h"
#include "platform_param.h"

namespace Aws {

    namespace Iot {

        namespace JsonParse {

            /** 单条解析结果：cmd + data 的 JSON 字符串 */
            struct ParsedAwsServiceCommand {
                std::string cmd;
                std::string data_json;
            };

            /**
             * @brief 原始AWS协议提取有效数据（待执行指令，顺序即处理顺序）
             * @return (code, error_msg, commands)；code: 0 成功，-1 解析失败，1 无需处理
             * @note DocumentsTopic：previous.state.desired 中同时存在的 silent_ota、ctl_rtk_base、cmd/data 均会入列，不再互斥丢弃
             * @param topic 话题
             * @param message 消息
             */
            inline std::tuple<int, std::string, std::vector<ParsedAwsServiceCommand>>
            ParseServiceMessageToCommandList(const std::string &topic, const std::string &message) {
                std::vector<ParsedAwsServiceCommand> items;

                // 1. 处理DocumentsTopic话题 支持后台离线指令处理
                if (topic == PLATFORM_PARAM->DocumentsTopic()) {
                    try {
                        nlohmann::json message_json = nlohmann::json::parse(message);
                        nlohmann::json desired_json = message_json["previous"]["state"]["desired"];
                        if (desired_json.contains("silent_ota")) {
                            items.push_back({"silent_ota", desired_json["silent_ota"].dump()});
                            LOGW("cmd:%s, data_json:%s\n", items.back().cmd.c_str(), items.back().data_json.c_str());
                        }
                        if (desired_json.contains("ctl_rtk_base")) {
                            items.push_back({"ctl_rtk_base", desired_json["ctl_rtk_base"].dump()});
                            LOGW("cmd:%s, data_json:%s\n", items.back().cmd.c_str(), items.back().data_json.c_str());
                        }
                        if (items.empty()) {
                            LOGW("there is no cmd/data in desired");
                        }
                        return std::make_tuple(0, "", std::move(items));
                    } catch (...) {
                        return std::make_tuple(-1, "parse message failed", std::vector<ParsedAwsServiceCommand>{});
                    }
                }

                // 2. 处理ServiceTopic话题 支持在线指令处理
                // 首先检查是否有 url_prefix_target 字段（特殊处理）
                try {
                    nlohmann::json message_json = nlohmann::json::parse(message);
                    if (message_json.contains("state") && message_json["state"].contains("desired") &&
                        message_json["state"]["desired"].contains("url_prefix_target")) {
                        nlohmann::json target = message_json["state"]["desired"]["url_prefix_target"];
                        items.push_back({"url_prefix_target", target.dump()});
                        return std::make_tuple(0, "", std::move(items));
                    }
                } catch (...) {
                    // 忽略解析错误，继续后续流程
                }
                
                try {
                    nlohmann::json message_json = nlohmann::json::parse(message);
                    std::string cmd = message_json["state"]["desired"]["cmd"].get<std::string>();
                    std::string data_json = message_json["state"]["desired"]["data"].dump();
                    items.push_back({std::move(cmd), std::move(data_json)});
                    return std::make_tuple(0, "", std::move(items));
                } catch (...) {
                    try {
                        nlohmann::json message_json = nlohmann::json::parse(message);
                        if (message_json.contains("state") && message_json["state"].contains("desired") &&
                            message_json["state"]["desired"].contains("req_data")) {
                            return std::make_tuple(1, "no need handle", std::vector<ParsedAwsServiceCommand>{});
                        }
                        if (message_json.contains("state") && message_json["state"].contains("reported")) {
                            return std::make_tuple(1, "no need handle", std::vector<ParsedAwsServiceCommand>{});
                        }
                    } catch (...) {
                        return std::make_tuple(-1, "parse message failed", std::vector<ParsedAwsServiceCommand>{});
                    }

                    return std::make_tuple(-1, "parse message failed", std::vector<ParsedAwsServiceCommand>{});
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