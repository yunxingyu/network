/**
 * @file agora_config.cpp
 * @brief Agora 后端配置自解析实现。
 */

#include "agora_config.h"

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

    void AgoraConfigParser::Parse(const YAML::Node &yaml, AgoraCfg &c) {
        c.app_id = yaml["agora_app_id"].as<std::string>(c.app_id);
        c.channel = yaml["agora_channel"].as<std::string>(c.channel);
        c.token = yaml["agora_token"].as<std::string>(c.token);
        c.license = yaml["agora_license"].as<std::string>(c.license);
        c.sdk_log_dir = yaml["agora_sdk_log_dir"].as<std::string>(c.sdk_log_dir);
        c.uid = yaml["agora_uid"].as<uint32_t>(c.uid);
        c.area_code = yaml["agora_area_code"].as<uint32_t>(c.area_code);
        c.bwe_min_bps = yaml["agora_bwe_min_bps"].as<int32_t>(c.bwe_min_bps);
        c.bwe_max_bps = yaml["agora_bwe_max_bps"].as<int32_t>(c.bwe_max_bps);
        c.bwe_start_bps = yaml["agora_bwe_start_bps"].as<int32_t>(c.bwe_start_bps);
        c.audio_jitter_buffer = YamlBool(yaml, "agora_audio_jitter_buffer", c.audio_jitter_buffer);
        c.audio_decode = YamlBool(yaml, "agora_audio_decode", c.audio_decode);
        c.lan_accelerate = YamlBool(yaml, "agora_lan_accelerate", c.lan_accelerate);
        c.rtm_uid = yaml["agora_rtm_uid"].as<std::string>(c.rtm_uid);
        c.rtm_token = yaml["agora_rtm_token"].as<std::string>(c.rtm_token);
        c.rtc_token = yaml["agora_rtc_token"].as<std::string>(c.rtc_token);
        c.token_server_url = yaml["agora_token_server_url"].as<std::string>(c.token_server_url);
    }

} // namespace remote_stream
