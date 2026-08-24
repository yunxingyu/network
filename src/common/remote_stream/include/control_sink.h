/**
 * @file control_sink.h
 * @brief 控制指令下沉接口（依赖反转）。
 *        rs_core 定义此接口；宿主侧提供实现（EventBusControlSink / NullControlSink）。
 *        pipeline 收到的遥控指令经 IControlChannel → IControlSink 下发，
 *        rs_core 不解析业务语义（vel/home/exit 解析在宿主侧完成）。
 *        本头文件仅含 C++ 标准类型，不依赖任何平台 SDK 头（守红线）。
 */

#pragma once

#include <string>

namespace remote_stream {

    /**
     * @brief 控制指令下沉接口。
     *
     * 遥控指令（JSON 字符串）从 viewer 到达 pipeline 后，经 IControlChannel
     * 透传，最终由宿主侧 IControlSink 实现分发到 EventBus / 串口 / 日志等。
     * 合约：rs_core 仅透传原始字符串，不含业务语义。
     */
    class IControlSink {
    public:
        virtual ~IControlSink() = default;

        /// 下发一条控制指令（UTF-8 JSON 原文）
        /// @param raw_json 原始控制消息，如 {"t":"vel","v":200,"w":100}
        virtual void OnRemoteCommand(const std::string &raw_json) = 0;
    };

    /// 空控制下沉（host 平台 / 不需要遥控时使用）
    class NullControlSink : public IControlSink {
    public:
        void OnRemoteCommand(const std::string &) override {}
    };

} // namespace remote_stream
