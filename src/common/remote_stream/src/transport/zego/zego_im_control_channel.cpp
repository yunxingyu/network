/**
 * @file zego_im_control_channel.cpp
 * @brief Zego IM 控制通道实现（当前为 stub，对齐 Agora RtmControlChannel 现状）。
 *        实际 IM 收发逻辑在 ZegoTransport 中：
 *          收：onIMRecvBroadcastMessage / onIMRecvCustomCommand → OnControlMessage
 *          发：engine->sendBroadcastMessage（ZegoTransport 内直接调用）
 *        完整重构时把 IM 初始化 + 收发桥接移入此处（与 RtmControlChannel 同 TODO）。
 */

#include "zego_im_control_channel.h"

namespace remote_stream {

    void ZegoImControlChannel::OnRemoteCommand(const std::string &raw_json) {
        // Stub: 实际 IM 接收在 ZegoTransport::OnIMBroadcastMessage / OnIMCustomCommand。
        (void)raw_json;
    }

    void ZegoImControlChannel::SendStatus(const std::string &json) {
        // Stub: ZegoTransport 内部直接 engine->sendBroadcastMessage。
        (void)json;
    }

} // namespace remote_stream
