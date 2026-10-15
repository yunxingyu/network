/**
 * @file kvs_config.cpp
 * @brief KVS 后端配置自解析实现。
 */

#include "kvs_config.h"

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

    void KvsConfigParser::Parse(const YAML::Node &yaml, KvsCfg &c) {
        c.credential_url = yaml["kvs_credential_url"].as<std::string>(c.credential_url);
        c.access_key = yaml["kvs_access_key"].as<std::string>(c.access_key);
        c.secret_key = yaml["kvs_secret_key"].as<std::string>(c.secret_key);
        c.session_token = yaml["kvs_session_token"].as<std::string>(c.session_token);
        c.region = yaml["kvs_region"].as<std::string>(c.region);
        c.channel_name = yaml["kvs_channel_name"].as<std::string>(c.channel_name);
        c.cognito_pool_id = yaml["kvs_cognito_pool_id"].as<std::string>(c.cognito_pool_id);
        c.iot_endpoint = yaml["kvs_iot_endpoint"].as<std::string>(c.iot_endpoint);
        c.iot_role_alias = yaml["kvs_iot_role_alias"].as<std::string>(c.iot_role_alias);
        c.iot_cert_path = yaml["kvs_iot_cert_path"].as<std::string>(c.iot_cert_path);
        c.iot_private_key_path = yaml["kvs_iot_private_key_path"].as<std::string>(c.iot_private_key_path);
        c.iot_ca_cert_path = yaml["kvs_iot_ca_cert_path"].as<std::string>(c.iot_ca_cert_path);
        c.enable_turn = YamlBool(yaml, "kvs_enable_turn", c.enable_turn);
        c.enable_twcc = YamlBool(yaml, "kvs_enable_twcc", c.enable_twcc);
        c.max_bitrate_bps = yaml["kvs_max_bitrate_bps"].as<int32_t>(c.max_bitrate_bps);
        c.min_bitrate_bps = yaml["kvs_min_bitrate_bps"].as<int32_t>(c.min_bitrate_bps);
        c.start_bitrate_bps = yaml["kvs_start_bitrate_bps"].as<int32_t>(c.start_bitrate_bps);
    }

} // namespace remote_stream
