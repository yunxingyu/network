/**
 * @file transport_backend.h
 * @brief 传输后端自描述结构体 + RegisterBackend 注册函数。
 *        每个后端在其 .cpp 底部定义 static const TransportBackend +
 *        调用 RegisterBackend() 即可完成编译期自注册。
 *        新增后端 = 新建 1 个目录 + ~8 个文件，不改任何已有代码。
 *
 *        本头文件仅含 C++ 标准类型 + YAML::Node 前向声明，不依赖任何厂商 SDK 头（守红线）。
 */

#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

// ── 前置声明（全局命名空间）──────────────────────────────────────────────

namespace YAML {
    class Node;
} // 匹配 yaml-cpp 的 ::YAML::Node

namespace remote_stream {

    class StreamTransport;
    class IControlChannel;
    class ICredentialProvider;

    // ── TransportBackend 自描述结构体 ─────────────────────────────────────────

    /// 一个完全自描述的传输后端。每个后端在 .cpp 底部定义 static const 实例 +
    /// 调用 RegisterBackend()，编译后即可被 RsDaemon 按名发现和创建。
    struct TransportBackend {
        const char *name; // "agora" / "kvs" / "p2p" / "self_webrtc"

        // ── 工厂方法 ──
        std::unique_ptr<StreamTransport> (*create_transport)();
        std::unique_ptr<ICredentialProvider> (*create_credentials)();
        std::unique_ptr<IControlChannel> (*create_control)();

        // ── 配置自解析 ──
        /// 从 YAML 节点解析后端专属配置，写入 out（由调用方提供后端专属结构体内存）。
        /// out 指向的类型由后端自己定义，调用方（AppConfig）不感知。
        void (*parse_config)(const class YAML::Node &yaml, void *out);

        // ── 构建信息 ──
        const char *sdk_target;   // CMake target 名（空 = 无额外 SDK）
        const char *sdk_lib_path; // 预编译库路径（空 = header-only）
    };

    // ── 注册表 ────────────────────────────────────────────────────────────────

    /// 注册一个后端（编译期静态初始化阶段调用）
    void RegisterBackend(const TransportBackend &backend);

    /// 按名查找后端，未注册返回 nullptr
    const TransportBackend *FindBackend(const std::string &name);

    /// 已注册的后端名列表（诊断/日志用）
    std::vector<std::string> ListBackends();

} // namespace remote_stream
