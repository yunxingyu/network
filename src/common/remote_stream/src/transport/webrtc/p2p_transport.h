/**
 * @file p2p_transport.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 局域网 P2P WebRTC 后端：组合 WebRtcSession + LocalHttpSignaler，
 *        实现 StreamTransport 接口。设备内嵌 HTTP 信令端点，App 直连设备 IP 交换 SDP，
 *        仅 host candidate 单跳直连，零云端、离线可用。
 * @version 0.1
 * @date 2026-07-06
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <atomic>

#include "local_http_signaler.h"
#include "stream_transport.h"
#include "webrtc_session.h"

namespace remote_stream {

    class P2pTransport : public StreamTransport {
    public:
        P2pTransport();
        ~P2pTransport();

        int Init(const TransportConfig &cfg, StreamTransportListener *listener) override;
        void Fini() override;
        bool IsConnected() const override;
        int SendVideo(const VideoPacket &pkt) override;

    private:
        std::atomic<bool> inited_{false};
        StreamTransportListener *listener_{nullptr};

        WebRtcSession session_;
        LocalHttpSignaler http_;
    };

} // namespace remote_stream
