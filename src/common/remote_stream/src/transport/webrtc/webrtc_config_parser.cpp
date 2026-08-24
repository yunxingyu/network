/**
 * @file webrtc_config_parser.cpp
 * @brief WebRTC 后端配置自解析实现。
 */

#include "webrtc_config_parser.h"

namespace remote_stream {

    namespace {

        bool YamlBool(const YAML::Node &n, const char *key, bool def) {
            const YAML::Node &v = n[key];
            if (!v || !v.IsDefined()) return def;
            bool b;
            if (YAML::convert<bool>::decode(v, b)) return b;
            int i;
            if (YAML::convert<int>::decode(v, i)) return i != 0;
            return def;
        }

    } // namespace

    void WebRtcConfigParser::Parse(const YAML::Node &yaml, WebRtcCfg &c) {
        c.listen_port = yaml["webrtc_listen_port"].as<int32_t>(c.listen_port);
        c.enable_mdns = YamlBool(yaml, "webrtc_enable_mdns", c.enable_mdns);
        c.signaling_url = yaml["webrtc_signaling_url"].as<std::string>(c.signaling_url);
        c.device_id = yaml["webrtc_device_id"].as<std::string>(c.device_id);
        c.stun_url = yaml["webrtc_stun_url"].as<std::string>(c.stun_url);
        c.turn_url = yaml["webrtc_turn_url"].as<std::string>(c.turn_url);
        c.turn_username = yaml["webrtc_turn_username"].as<std::string>(c.turn_username);
        c.turn_credential = yaml["webrtc_turn_credential"].as<std::string>(c.turn_credential);
        c.web_root = yaml["webrtc_web_root"].as<std::string>(c.web_root);
    }

} // namespace remote_stream
