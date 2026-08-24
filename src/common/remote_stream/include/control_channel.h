/**
 * @file control_channel.h
 * @brief 遥控通道抽象接口。将「视频推流」和「远程控制」解耦：
 *        视频推流走 StreamTransport::SendVideo，
 *        远程控制走 IControlChannel（RTM / DataChannel / Null）。
 *
 *        本头文件仅含 C++ 标准类型，不依赖任何厂商 SDK 头（守红线）。
 */

#pragma once

#include <string>

namespace remote_stream {

    /**
     * @brief 遥控通道接口。各后端自己选择控制通道实现：
     *
     *   Agora      → RtmControlChannel（RTM 消息通道）
     *   KVS        → DataChannelControl（WebRTC DataChannel）
     *   P2P        → DataChannelControl（WebRTC DataChannel）
     *   SelfWebRTC → DataChannelControl（WebRTC DataChannel）
     *   不需要遥控 → NullControlChannel（空实现）
     *
     * 线程模型：OnRemoteCommand 在厂商 SDK 线程触发，必须非阻塞（只入队/置标志）。
     */
    class IControlChannel {
    public:
        virtual ~IControlChannel() = default;

        /// 初始化控制通道（由 StreamTransport::Init 内部调用）
        virtual int Init() = 0;

        /// 释放控制通道资源（幂等，可重入）
        virtual void Fini() = 0;

        /// 收到远程控制指令（viewer → 设备），原始 JSON/UTF-8 字符串。
        /// 控制通道只负责透传，不解析业务语义。
        /// @param raw_json 原始控制消息
        virtual void OnRemoteCommand(const std::string &raw_json) = 0;

        /// 向 viewer 发送设备状态
        /// @param json 状态 JSON 字符串
        virtual void SendStatus(const std::string &json) = 0;

        /// 控制通道是否已连接（可收发消息）
        virtual bool IsConnected() const = 0;
    };

    // ── 内置实现 ─────────────────────────────────────────────────────────────

    /// 空控制通道（后端不需要遥控时使用）
    class NullControlChannel : public IControlChannel {
    public:
        int Init() override { return 0; }
        void Fini() override {}
        void OnRemoteCommand(const std::string &) override {}
        void SendStatus(const std::string &) override {}
        bool IsConnected() const override { return false; }
    };

} // namespace remote_stream
