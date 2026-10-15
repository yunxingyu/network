/**
 * @file data_channel_control.h
 * @brief WebRTC DataChannel 控制通道：KVS / P2P / SelfWebRTC 三后端共用。
 *        本文件属于 src/transport/webrtc/ 后端目录，自包含。
 */

#pragma once

#include "control_channel.h"

namespace remote_stream {

    /// WebRTC DataChannel 控制通道。封装 DataChannel 收发，
    /// 外部只看到 IControlChannel 接口。
    class DataChannelControl : public IControlChannel {
    public:
        DataChannelControl() = default;
        ~DataChannelControl() override = default;

        int Init() override { return 0; }
        void Fini() override {}
        void OnRemoteCommand(const std::string &raw_json) override;
        void SendStatus(const std::string &json) override;
        bool IsConnected() const override { return false; } // TODO: bind DataChannel state
    };

} // namespace remote_stream
