/**
 * @file stream_transport_registry.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 传输后端注册表实现。
 * @version 0.1
 * @date 2026-06-29
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "registry/stream_transport_registry.h"

#include <mutex>
#include <unordered_map>

// 为 std::unique_ptr<StreamTransport> 提供完整类型（本 TU 不构造/销毁它，
// 但显式包含接口头更稳妥，避免不完整类型删报错）。
#include "stream_transport.h"

namespace remote_stream {

    namespace {
        std::mutex &RegistryMutex() {
            static std::mutex m;
            return m;
        }

        // Meyers 单例：函数局部 static 按需构造，规避跨 TU 静态初始化顺序问题
        // （后端在静态初始化期调用 RegisterTransport 时，map 必然先就绪）。
        std::unordered_map<std::string, TransportCreator> &RegistryMap() {
            static std::unordered_map<std::string, TransportCreator> m;
            return m;
        }
    } // namespace

    void RegisterTransport(const std::string &name, TransportCreator creator) {
        std::lock_guard<std::mutex> lock(RegistryMutex());
        RegistryMap()[name] = std::move(creator);
    }

    std::unique_ptr<StreamTransport> CreateTransport(const std::string &name) {
        std::lock_guard<std::mutex> lock(RegistryMutex());
        auto it = RegistryMap().find(name);
        if (it == RegistryMap().end()) {
            return nullptr;
        }
        return it->second();
    }

    std::vector<std::string> ListTransports() {
        std::lock_guard<std::mutex> lock(RegistryMutex());
        std::vector<std::string> names;
        names.reserve(RegistryMap().size());
        for (const auto &kv : RegistryMap()) {
            names.push_back(kv.first);
        }
        return names;
    }

} // namespace remote_stream
