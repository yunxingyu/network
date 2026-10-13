/**
 * @file kvs_config.h
 * @brief KVS 后端专属配置自解析。
 */

#pragma once

#include "transport_config.h"
#include <yaml-cpp/yaml.h>

namespace remote_stream {

    struct KvsConfigParser {
        static void Parse(const YAML::Node &yaml, KvsCfg &out);
    };

} // namespace remote_stream
