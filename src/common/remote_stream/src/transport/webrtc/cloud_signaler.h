#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include "transport_config.h"

namespace remote_stream {

    class CloudSignaler {
    public:
        struct Callbacks {
            std::function<void()> on_connected;
            std::function<void()> on_disconnected;
            // 收到 viewer 的 offer：sdp 为 SDP 正文（已从嵌套 sdp.sdp 解出），peer_id 为对端
            // 标识（来自报文 from，回 answer/bye 时用作 to）。
            std::function<void(const std::string &sdp, const std::string &peer_id)> on_offer;
            // 收到 viewer trickle candidate：candidate 为 candidate 行正文，mid 为 sdpMid。
            std::function<void(const std::string &candidate, const std::string &mid)> on_candidate;
        };

        CloudSignaler();
        ~CloudSignaler();

        CloudSignaler(const CloudSignaler &) = delete;
        CloudSignaler &operator=(const CloudSignaler &) = delete;

        int Start(const WebRtcCfg &cfg, Callbacks cb);
        void Stop();

        int SendAnswer(const std::string &sdp);
        int SendCandidate(const std::string &candidate, const std::string &mid);
        int SendBye();

        bool IsConnected() const;

    private:
        class Impl;
        std::unique_ptr<Impl> impl_;
    };

} // namespace remote_stream