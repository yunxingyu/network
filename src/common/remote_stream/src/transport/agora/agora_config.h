/**
 * @file agora_config.h
 * @brief Agora 后端专属配置自解析。解析 AgoraCfg（定义在 transport_config.h）。
 *        新增后端时，本文件连同 agora_config.cpp 即为该后端的 YAML 映射。
 */

#pragma once

#include "transport_config.h"
#include <yaml-cpp/yaml.h>

namespace remote_stream {

    /// Agora 后端配置自解析器（从 YAML 节点填充 AgoraCfg）
    struct AgoraConfigParser {
        static void Parse(const YAML::Node &yaml, AgoraCfg &out);
    };

} // namespace remote_stream
