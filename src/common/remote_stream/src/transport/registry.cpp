/**
 * @file registry.cpp
 * @brief TransportBackend 注册表实现。RegisterBackend / FindBackend / ListBackends。
 */

#include "transport_backend.h"

namespace remote_stream {

    namespace {

        std::mutex &RegistryMutex() {
            static std::mutex m;
            return m;
        }

        // 按 name 索引的注册表。Meyers 单例：后端静态初始化期调用 RegisterBackend
        // 时 map 必然已就绪（规避跨 TU 静态初始化顺序问题）。
        std::unordered_map<std::string, TransportBackend> &RegistryMap() {
            static std::unordered_map<std::string, TransportBackend> m;
            return m;
        }

    } // namespace

    void RegisterBackend(const TransportBackend &backend) {
        std::lock_guard<std::mutex> lock(RegistryMutex());
        RegistryMap()[backend.name] = backend;
    }

    const TransportBackend *FindBackend(const std::string &name) {
        std::lock_guard<std::mutex> lock(RegistryMutex());
        auto it = RegistryMap().find(name);
        if (it == RegistryMap().end()) return nullptr;
        return &it->second;
    }

    std::vector<std::string> ListBackends() {
        std::lock_guard<std::mutex> lock(RegistryMutex());
        std::vector<std::string> names;
        names.reserve(RegistryMap().size());
        for (const auto &kv : RegistryMap()) {
            names.push_back(kv.first);
        }
        return names;
    }

} // namespace remote_stream
