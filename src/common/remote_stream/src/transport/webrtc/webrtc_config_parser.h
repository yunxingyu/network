/**
 * @file webrtc_config_parser.h
 * @brief WebRTC（P2P/SelfWebRTC）后端专属配置自解析。
 */

#pragma once

#include "transport_config.h"
#include <yaml-cpp/yaml.h>

namespace remote_stream {

    struct WebRtcConfigParser {
        static void Parse(const YAML::Node &yaml, WebRtcCfg &out);
    };

} // namespace remote_stream
