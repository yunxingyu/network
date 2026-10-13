/**
 * @file zego_config.h
 * @brief Zego 后端专属配置自解析。解析 ZegoCfg（定义在 transport_config.h）。
 *        新增后端时，本文件连同 zego_config.cpp 即为该后端的 YAML 映射。
 */

#pragma once

#include "transport_config.h"
#include <yaml-cpp/yaml.h>

namespace remote_stream {

    /// Zego 后端配置自解析器（从 YAML 节点填充 ZegoCfg）
    struct ZegoConfigParser {
        static void Parse(const YAML::Node &yaml, ZegoCfg &out);
    };

} // namespace remote_stream
