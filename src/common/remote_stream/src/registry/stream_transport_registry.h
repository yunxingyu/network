/**
 * @file stream_transport_registry.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 传输后端注册表。各后端 .cpp 在静态初始化期自注册，运行时按名创建。
 *        新增厂商 = 新增一个 transport/<vendor>/ 实现并自注册，core 层无需改动。
 * @version 0.1
 * @date 2026-06-29
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace remote_stream {

    class StreamTransport;

    /// 后端构造器：返回一个新的传输后端实例
    using TransportCreator = std::function<std::unique_ptr<StreamTransport>()>;

    /**
     * @brief 注册一个传输后端。各后端 .cpp 在静态初始化期调用（自注册）。
     * @param name     后端名，如 "agora"
     * @param creator  构造器
     */
    void RegisterTransport(const std::string &name, TransportCreator creator);

    /**
     * @brief 按名创建后端实例。
     * @return 实例；未注册名返回 nullptr
     */
    std::unique_ptr<StreamTransport> CreateTransport(const std::string &name);

    /// 已注册的后端名列表（诊断/日志用）
    std::vector<std::string> ListTransports();

} // namespace remote_stream
