#pragma once

#include <atomic>
#include <string>
#include <thread>

#include "cloud_signaler.h"
#include "stream_transport.h"
#include "webrtc_session.h"

namespace remote_stream {

    class SelfWebRtcTransport : public StreamTransport {
    public:
        SelfWebRtcTransport();
        ~SelfWebRtcTransport();

        int Init(const TransportConfig &cfg, StreamTransportListener *listener) override;
        void Fini() override;
        bool IsConnected() const override;
        int SendVideo(const VideoPacket &pkt) override;

    private:
        void OnOffer(const std::string &sdp, const std::string &peer_id);
        void OnRemoteCandidate(const std::string &candidate, const std::string &mid);
        // 周期刷新 TURN 凭证（5min TTL，每 4min 续）喂给 WebRtcSession，供 PC 重建用。
        void RefreshLoop(const std::string &ice_url);

        std::atomic<bool> inited_{false};
        std::atomic<bool> refresh_running_{false};
        StreamTransportListener *listener_{nullptr};

        WebRtcSession session_;
        CloudSignaler signaler_;
        std::string device_id_;
        std::thread refresh_thread_;
    };

} // namespace remote_stream