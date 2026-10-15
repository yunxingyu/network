/**
 * @file rtm_control_channel.cpp
 * @brief Agora RTM 控制通道实现（当前为 stub，完整实现待 RTM 逻辑从 agora_transport 剥离）。
 */

#include "rtm_control_channel.h"

namespace remote_stream {

    void RtmControlChannel::OnRemoteCommand(const std::string &raw_json) {
        // Stub: 实际 RTM 消息接收逻辑当前仍在 AgoraTransport::OnRtmData 中。
        // 完整重构时将 RTM 初始化 + login + 回调桥接移入此处。
        (void)raw_json;
    }

    void RtmControlChannel::SendStatus(const std::string &json) {
        // Stub: RTM 发送当前在 AgoraTransport 内部直接调用 agora_rtm_send_message。
        (void)json;
    }

} // namespace remote_stream
