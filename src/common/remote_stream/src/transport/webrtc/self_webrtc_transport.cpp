#include "self_webrtc_transport.h"

#include <chrono>
#include <cstring>
#include <thread>
#include <utility>

#include "control_channel.h"
#include "credential_provider.h"
#include "data_channel_control.h"
#include "ice_server_fetcher.h"
#include "ld_log.h"
#include "registry/stream_transport_registry.h"
#include "transport_backend.h"
#include "webrtc_config_parser.h"

namespace remote_stream {

    static const char *kTag = "SelfWebRtcTransport";

    // 由 signaling_url（wss://signal.<d>/ws）推导 /ice-servers URL（https://signal.<d>/ice-servers?device_id=<id>）。
    static std::string DeriveIceServersUrl(const std::string &signaling_url,
                                           const std::string &device_id) {
        std::string host;
        const char *schemes[] = {"wss://", "https://", "ws://", "http://"};
        for (auto sc : schemes) {
            auto n = std::strlen(sc);
            if (signaling_url.compare(0, n, sc) == 0) {
                std::string rest = signaling_url.substr(n);
                auto slash = rest.find('/');
                host = (slash == std::string::npos) ? rest : rest.substr(0, slash);
                break;
            }
        }
        if (host.empty()) return "";
        // scheme 跟随信令：wss→https、ws→http。ldrobot 等信令服务无 TLS，
        // 若硬编码 https 会因为 TLS 握手失败而拉不到 /ice-servers（退回静态 STUN，跨网打不通）。
        bool is_tls = (signaling_url.compare(0, 6, "wss://") == 0);
        std::string scheme = is_tls ? "https" : "http";
        std::string url = scheme + "://" + host + "/ice-servers";
        if (!device_id.empty()) url += "?device_id=" + device_id;
        return url;
    }

    SelfWebRtcTransport::SelfWebRtcTransport() = default;
    SelfWebRtcTransport::~SelfWebRtcTransport() { Fini(); }

    int SelfWebRtcTransport::Init(const TransportConfig &cfg,
                                  StreamTransportListener *listener) {
        if (inited_.load()) return 0;
        if (!listener) {
            LOGE("[%s] listener is null", kTag);
            return -1;
        }
        listener_ = listener;
        auto &webrtc_src = *static_cast<WebRtcCfg *>(cfg.backend_config);
        device_id_ = webrtc_src.device_id;

        // 拷贝 webrtc 配置，按需注入 /ice-servers 拉取的动态 ICE servers（含 TURN relay 凭证）。
        // 跨网两端多在 CGNAT/对称 NAT 后，P2P 打不通，必须 TURN relay；凭证 5min 由服务端签发。
        WebRtcCfg webrtc_cfg = webrtc_src;
        std::string ice_url = DeriveIceServersUrl(webrtc_src.signaling_url, webrtc_src.device_id);
        if (!ice_url.empty()) {
            LOGI("[%s] 拉取 ICE servers: %s", kTag, ice_url.c_str());
            auto servers = FetchIceServers(ice_url);
            if (!servers.empty()) {
                webrtc_cfg.ice_servers = std::move(servers);
            } else {
                LOGW("[%s] /ice-servers 拉取失败，退回 yaml 静态 STUN（跨网可能打不通）", kTag);
            }
        }

        WebRtcSession::Callbacks session_cb;
        session_cb.on_connected = [this]() {
            if (listener_) listener_->OnConnected();
        };
        session_cb.on_disconnected = [this]() {
            if (listener_) listener_->OnDisconnected();
        };
        session_cb.on_request_key_frame = [this]() {
            if (listener_) listener_->OnRequestKeyFrame();
        };
        session_cb.on_target_bitrate = [this](int bps) {
            if (listener_) listener_->OnTargetBitrateChanged(bps);
        };
        session_cb.on_downstream_audio = [this](const AudioFrame &frame) {
            if (listener_) listener_->OnDownstreamAudio(frame);
        };
        session_cb.on_control_message = [this](const std::string &msg) {
            if (listener_) listener_->OnControlMessage(msg);
        };
        // Trickle ICE: 本端候选收集到立即经信令通道转发对端,不等 TURN 收集完成。
        // 让 viewer 尽早开始 srflx↔srflx 连通性检查,提高 P2P 打洞成功率。
        session_cb.on_local_candidate = [this](const std::string &candidate, const std::string &mid) {
            // 信号器可能尚未就绪(join 未完成),静默忽略早期候选。一定轮次后信令连上后会重发。
            signaler_.SendCandidate(candidate, mid);
        };

        if (session_.Start(webrtc_cfg, std::move(session_cb)) != 0) {
            LOGE("[%s] WebRtcSession Start failed", kTag);
            return -2;
        }

        // 拿到动态 ice_servers 时，起后台线程周期刷新 TURN 凭证（5min TTL），供 PC 重建用。
        if (!webrtc_cfg.ice_servers.empty() && !ice_url.empty()) {
            refresh_running_.store(true);
            refresh_thread_ = std::thread(&SelfWebRtcTransport::RefreshLoop, this, ice_url);
        }

        CloudSignaler::Callbacks sig_cb;
        sig_cb.on_connected = []() {
            LOGI("[%s] Signaler connected", kTag);
        };
        sig_cb.on_disconnected = [this]() {
            LOGW("[%s] Signaler disconnected", kTag);
        };
        sig_cb.on_offer = [this](const std::string &sdp, const std::string &peer_id) {
            OnOffer(sdp, peer_id);
        };
        sig_cb.on_candidate = [this](const std::string &candidate, const std::string &mid) {
            OnRemoteCandidate(candidate, mid);
        };

        if (signaler_.Start(webrtc_cfg, std::move(sig_cb)) != 0) {
            LOGE("[%s] CloudSignaler Start failed", kTag);
            session_.Stop();
            return -3;
        }

        inited_.store(true);
        LOGI("[%s] Init OK, signaling=%s device=%s", kTag,
             webrtc_src.signaling_url.c_str(), webrtc_src.device_id.c_str());
        return 0;
    }

    void SelfWebRtcTransport::Fini() {
        if (!inited_.exchange(false)) return;
        refresh_running_.store(false); // 先停刷新线程（避免与 session_.Stop 竞争）
        if (refresh_thread_.joinable()) refresh_thread_.join();
        signaler_.Stop();
        session_.Stop();
        listener_ = nullptr;
        LOGI("[%s] Fini OK", kTag);
    }

    bool SelfWebRtcTransport::IsConnected() const {
        return session_.IsConnected();
    }

    int SelfWebRtcTransport::SendVideo(const VideoPacket &pkt) {
        if (!inited_.load()) return -1;
        return session_.WriteVideo(pkt);
    }

    void SelfWebRtcTransport::OnOffer(const std::string &sdp, const std::string &peer_id) {
        // peer_id 已由 CloudSignaler 记录为对端，SendAnswer 会自动寻址，此处不必再传。
        (void)peer_id;
        std::string answer;
        int ret = session_.SetRemoteOfferAndWaitAnswer(sdp, &answer);
        if (ret != 0) {
            LOGE("[%s] SetRemoteOfferAndWaitAnswer failed: %d", kTag, ret);
            return;
        }
        ret = signaler_.SendAnswer(answer);
        if (ret != 0) {
            LOGE("[%s] SendAnswer failed: %d", kTag, ret);
        }
    }

    void SelfWebRtcTransport::OnRemoteCandidate(const std::string &candidate,
                                                const std::string &mid) {
        // Trickle ICE：viewer 增量上报的 candidate 喂给 PC，补齐 vanilla answer 之外的远端路径。
        int ret = session_.AddRemoteCandidate(candidate, mid);
        if (ret != 0) {
            LOGW("[%s] AddRemoteCandidate failed: %d (mid=%s)", kTag, ret, mid.c_str());
        }
    }

    void SelfWebRtcTransport::RefreshLoop(const std::string &ice_url) {
        // TURN REST 凭证 5min TTL，每 4min 续（留 1min 余量）。coturn 仅 ALLOCATE 校验凭证，
        // 单连接存活过 TTL 没问题；刷新是为「PC 重建（重连）时用的是未过期凭证」。
        constexpr int kIntervalSec = 240;
        LOGI("[%s] 凭证刷新线程启动，间隔 %ds", kTag, kIntervalSec);
        while (refresh_running_.load()) {
            for (int i = 0; i < kIntervalSec * 10 && refresh_running_.load(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            if (!refresh_running_.load()) break;
            auto servers = FetchIceServers(ice_url);
            if (!servers.empty()) {
                session_.UpdateIceServers(servers);
            } else {
                LOGW("[%s] 凭证刷新 fetch 失败，保留旧值", kTag);
            }
        }
        LOGI("[%s] 凭证刷新线程退出", kTag);
    }

    static const remote_stream::TransportBackend kSelfWebRtcBackend{
        "self_webrtc",
        [] { return std::unique_ptr<remote_stream::StreamTransport>(std::make_unique<SelfWebRtcTransport>()); },
        [] { return std::unique_ptr<remote_stream::ICredentialProvider>(std::make_unique<NullCredentialProvider>()); },
        [] { return std::unique_ptr<remote_stream::IControlChannel>(std::make_unique<DataChannelControl>()); },
        [](const YAML::Node &yaml, void *out) {
            WebRtcConfigParser::Parse(yaml, *static_cast<WebRtcCfg *>(out));
        },
        "datachannel",
        nullptr,
    };
    static const bool kSelfWebRtcTransportRegistered = [] {
        RegisterTransport("self_webrtc", []() -> std::unique_ptr<StreamTransport> {
            return std::make_unique<SelfWebRtcTransport>();
        });
        return true;
    }();
    static const bool kSelfWebRtcRegistered = [] {
        remote_stream::RegisterBackend(kSelfWebRtcBackend);
        return true;
    }();

} // namespace remote_stream