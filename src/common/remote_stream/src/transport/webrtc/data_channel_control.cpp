/**
 * @file data_channel_control.cpp
 * @brief WebRTC DataChannel 控制通道实现（当前为 stub，完整实现待从各 transport 剥离）。
 */

#include "data_channel_control.h"

namespace remote_stream {

    void DataChannelControl::OnRemoteCommand(const std::string &raw_json) {
        // Stub: 实际 DataChannel 消息接收逻辑当前仍在各 transport 的
        // WebRtcSession::OnDataChannelMessage 中。
        (void)raw_json;
    }

    void DataChannelControl::SendStatus(const std::string &json) {
        // Stub: DataChannel 发送当前在各 transport 内部直接调用。
        (void)json;
    }

} // namespace remote_stream
