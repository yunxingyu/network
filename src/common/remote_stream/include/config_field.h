/**
 * @file config_field.h
 * @brief ConfigField — 配置字段自描述，替代手工 YAML 逐字段映射。
 *        AppConfig 注册字段列表后，Load / Emit 自动遍历。
 *        新增配置字段 = 加一行 ConfigField 注册，不改 Load/Emit 逻辑。
 */

#pragma once

#include <cstdint>
#include <string>
#include <yaml-cpp/yaml.h>

namespace remote_stream {

    enum class ConfigFieldType : uint8_t {
        STRING,
        INT32,
        UINT32,
        BOOL,
        INT64,
    };

    struct ConfigField {
        const char *yaml_key; // "agora_app_id"
        void *value_ptr;      // &c.agora.app_id
        ConfigFieldType type;
        bool hot_reloadable; // true = Reload 生效，false = 需重建
    };

    // ── 辅助函数 ──────────────────────────────────────────────────────────

    inline bool YamlReadBool(const YAML::Node &n, const char *key, bool def) {
        const YAML::Node &v = n[key];
        if (!v || !v.IsDefined()) return def;
        bool b;
        if (YAML::convert<bool>::decode(v, b)) return b;
        int i;
        if (YAML::convert<int>::decode(v, i)) return i != 0;
        return def;
    }

    inline void ConfigFieldLoad(const YAML::Node &yaml, const ConfigField &f) {
        switch (f.type) {
        case ConfigFieldType::STRING:
            *static_cast<std::string *>(f.value_ptr) =
                yaml[f.yaml_key].as<std::string>(*static_cast<std::string *>(f.value_ptr));
            break;
        case ConfigFieldType::INT32:
            *static_cast<int32_t *>(f.value_ptr) =
                yaml[f.yaml_key].as<int32_t>(*static_cast<int32_t *>(f.value_ptr));
            break;
        case ConfigFieldType::UINT32:
            *static_cast<uint32_t *>(f.value_ptr) =
                yaml[f.yaml_key].as<uint32_t>(*static_cast<uint32_t *>(f.value_ptr));
            break;
        case ConfigFieldType::BOOL:
            *static_cast<bool *>(f.value_ptr) =
                YamlReadBool(yaml, f.yaml_key, *static_cast<bool *>(f.value_ptr));
            break;
        case ConfigFieldType::INT64:
            *static_cast<int64_t *>(f.value_ptr) =
                yaml[f.yaml_key].as<int64_t>(*static_cast<int64_t *>(f.value_ptr));
            break;
        }
    }

    inline void ConfigFieldEmit(YAML::Emitter &out, const ConfigField &f) {
        out << YAML::Key << f.yaml_key;
        switch (f.type) {
        case ConfigFieldType::STRING:
            out << YAML::Value << *static_cast<std::string *>(f.value_ptr);
            break;
        case ConfigFieldType::INT32:
            out << YAML::Value << *static_cast<int32_t *>(f.value_ptr);
            break;
        case ConfigFieldType::UINT32:
            out << YAML::Value << *static_cast<uint32_t *>(f.value_ptr);
            break;
        case ConfigFieldType::BOOL:
            out << YAML::Value << *static_cast<bool *>(f.value_ptr);
            break;
        case ConfigFieldType::INT64:
            out << YAML::Value << *static_cast<int64_t *>(f.value_ptr);
            break;
        }
    }

} // namespace remote_stream
