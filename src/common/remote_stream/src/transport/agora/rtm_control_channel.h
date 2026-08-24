/**
 * @file rtm_control_channel.h
 * @brief Agora RTM 遥控通道：将 RTM 消息映射为 IControlChannel 接口。
 *        本文件属于 src/transport/agora/ 后端目录，自包含。
 */

#pragma once

#include "control_channel.h"

namespace remote_stream {

    /// Agora RTM 控制通道。封装 Agora RTM SDK 的收发逻辑，
    /// 外部只看到 IControlChannel 接口。
    class RtmControlChannel : public IControlChannel {
    public:
        RtmControlChannel() = default;
        ~RtmControlChannel() override = default;

        int Init() override { return 0; }
        void Fini() override {}
        void OnRemoteCommand(const std::string &raw_json) override;
        void SendStatus(const std::string &json) override;
        bool IsConnected() const override { return false; } // TODO: bind RTM state
    };

} // namespace remote_stream
