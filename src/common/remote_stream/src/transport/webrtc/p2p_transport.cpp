/**
 * @file p2p_transport.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief P2pTransport 实现：HTTP 信令收到 offer → 喂给 WebRtcSession 协商 → 回 answer。
 *        推流线程的 SendVideo 直接转发到 WebRtcSession。
 * @version 0.1
 * @date 2026-07-06
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "p2p_transport.h"

#include <utility>

#include "control_channel.h"
#include "credential_provider.h"
#include "data_channel_control.h"
#include "ld_log.h"
#include "registry/stream_transport_registry.h"
#include "transport_backend.h"
#include "webrtc_config_parser.h"

namespace remote_stream {

    static const char *kTag = "P2pTransport";

    P2pTransport::P2pTransport() = default;
    P2pTransport::~P2pTransport() { Fini(); }

    int P2pTransport::Init(const TransportConfig &cfg,
                           StreamTransportListener *listener) {
        if (inited_.load()) return 0;
        if (!listener) {
            LOGE("[%s] listener is null", kTag);
            return -1;
        }
        listener_ = listener;
        auto &webrtc_cfg = *static_cast<WebRtcCfg *>(cfg.backend_config);

        // WebRtcSession 回调 → StreamTransportListener（在 libdatachannel 内部线程触发，
        // 仅转发到上层，上层保证非阻塞：PipelineTransportListener 只原子置位/调编码器轻操作）。
        WebRtcSession::Callbacks cb;
        cb.on_connected = [this]() {
            if (listener_) listener_->OnConnected();
        };
        cb.on_disconnected = [this]() {
            if (listener_) listener_->OnDisconnected();
        };
        cb.on_request_key_frame = [this]() {
            if (listener_) listener_->OnRequestKeyFrame();
        };
        cb.on_target_bitrate = [this](int bps) {
            if (listener_) listener_->OnTargetBitrateChanged(bps);
        };
        cb.on_downstream_audio = [this](const AudioFrame &frame) {
            if (listener_) listener_->OnDownstreamAudio(frame);
        };
        cb.on_control_message = [this](const std::string &msg) {
            if (listener_) listener_->OnControlMessage(msg);
        };

        if (session_.Start(webrtc_cfg, std::move(cb)) != 0) {
            LOGE("[%s] WebRtcSession Start failed", kTag);
            return -2;
        }

        // HTTP 信令 handler：吸收 offer，返回 vanilla answer（含 candidate）。
        // 在 HttpSignaler 线程同步调用，协商耗时 ~1-3s，期间该连接占用（局域网单 peer 可接受）。
        auto port = static_cast<uint16_t>(webrtc_cfg.listen_port);
        LocalHttpSignaler::OfferHandler handler =
            [this](const std::string &offer, std::string *answer) -> int {
            int ret = session_.SetRemoteOfferAndWaitAnswer(offer, answer);
            if (ret != 0) {
                LOGE("[%s] SetRemoteOfferAndWaitAnswer failed: %d", kTag, ret);
            }
            return ret;
        };
        if (http_.Start(port, webrtc_cfg.web_root, std::move(handler)) != 0) {
            LOGE("[%s] HttpSignaler Start :%u failed", kTag, port);
            session_.Stop();
            return -3;
        }

        inited_.store(true);
        LOGI("[%s] Init OK, http_port=%u (POST /webrtc/offer)", kTag, port);
        return 0;
    }

    void P2pTransport::Fini() {
        if (!inited_.exchange(false)) return;
        // 顺序：先停 HTTP（join 信令线程），保证 handler 不再触达 session，再停 session。
        http_.Stop();
        session_.Stop();
        listener_ = nullptr;
        LOGI("[%s] Fini OK", kTag);
    }

    bool P2pTransport::IsConnected() const {
        return session_.IsConnected();
    }

    int P2pTransport::SendVideo(const VideoPacket &pkt) {
        if (!inited_.load()) return -1;
        return session_.WriteVideo(pkt);
    }

    static const remote_stream::TransportBackend kP2pBackend{
        "p2p",
        [] { return std::unique_ptr<remote_stream::StreamTransport>(std::make_unique<P2pTransport>()); },
        [] { return std::unique_ptr<remote_stream::ICredentialProvider>(std::make_unique<NullCredentialProvider>()); },
        [] { return std::unique_ptr<remote_stream::IControlChannel>(std::make_unique<DataChannelControl>()); },
        [](const YAML::Node &yaml, void *out) {
            WebRtcConfigParser::Parse(yaml, *static_cast<WebRtcCfg *>(out));
        },
        "datachannel",
        nullptr,
    };
    static const bool kP2pTransportRegistered = [] {
        RegisterTransport("p2p", []() -> std::unique_ptr<StreamTransport> {
            return std::make_unique<P2pTransport>();
        });
        return true;
    }();
    static const bool kP2pRegistered = [] {
        remote_stream::RegisterBackend(kP2pBackend);
        return true;
    }();

} // namespace remote_stream