/**
 * @file zego_config.cpp
 * @brief Zego 后端配置自解析实现。
 */

#include "zego_config.h"

namespace remote_stream {

    void ZegoConfigParser::Parse(const YAML::Node &yaml, ZegoCfg &c) {
        c.app_id = yaml["zego_app_id"].as<std::string>(c.app_id);
        c.app_sign = yaml["zego_app_sign"].as<std::string>(c.app_sign);
        c.token = yaml["zego_token"].as<std::string>(c.token);
        c.license = yaml["zego_license"].as<std::string>(c.license);
        c.room_id = yaml["zego_room_id"].as<std::string>(c.room_id);
        c.stream_id = yaml["zego_stream_id"].as<std::string>(c.stream_id);
        c.sdk_log_dir = yaml["zego_sdk_log_dir"].as<std::string>(c.sdk_log_dir);
        c.token_server_url = yaml["zego_token_server_url"].as<std::string>(c.token_server_url);
    }

} // namespace remote_stream
