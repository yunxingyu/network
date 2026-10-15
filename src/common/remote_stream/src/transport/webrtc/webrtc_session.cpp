/**
 * @file webrtc_session.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief libdatachannel PeerConnection 实现。answerer 角色：吸收 App 的 SDP offer →
 *        setLocalDescription 自动 createAnswer → 等 ICE gathering complete → 取
 *        localDescription（含全部 host candidate，vanilla ICE）回填。
 *        媒体面：H264 sendonly track + H264RtpPacketizer（Annex B StartSequence）+
 *        RTCP SR（时间戳同步）+ NACK（丢包重传）。
 *
 * libdatachannel 全部类型仅在本文本 include，对外头文件用 PImpl 隔离（红线）。
 * @version 0.1
 * @date 2026-07-06
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "webrtc_session.h"

#include <rtc/rtc.hpp>
#include <rtc/h264rtppacketizer.hpp>
#include <rtc/plihandler.hpp>
#include <rtc/rembhandler.hpp>
#include <rtc/rtcpnackresponder.hpp>
#include <rtc/rtcpsrreporter.hpp>
#include <rtc/rtpdepacketizer.hpp>
#include <rtc/rtppacketizationconfig.hpp>

#include <atomic>
#include <chrono>
#include <exception>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <variant>

#include "audio_decode.h"
#include "ld_log.h"

namespace remote_stream {

    static const char *kTag = "WebRtcSession";

    // 视频源标识。局域网单 peer 场景固定值即可；多 peer 时每路需唯一 SSRC。
    constexpr uint32_t kVideoSsrc = 1;
    constexpr int kH264PayloadType = 102;
    constexpr const char *kCname = "video-stream";
    constexpr const char *kMsid = "stream1"; // 必须非空（Chrome 拒收空 msid）
    constexpr const char *kTrackId = "video-track";

    // 下行音频解码 + 重采样见 transport/webrtc/audio_decode.h（Catmull-Rom 三次插值，
    // KVS/self_webrtc/p2p 三后端共用，消除原线性插值的频谱镜像失真）。

    class WebRtcSession::Impl {
    public:
        Callbacks cb;
        WebRtcCfg cfg;

        std::shared_ptr<rtc::PeerConnection> pc;
        std::shared_ptr<rtc::Track> track;
        std::shared_ptr<rtc::Track> audio_track; // 下行音频 recv track(PCMU)
        std::shared_ptr<rtc::RtpPacketizationConfig> rtp_config;

        // 下行音频解码复用缓冲(避免 onFrame 每包 malloc;仅 libdatachannel 收线程访问)
        std::vector<int16_t> pcm48_buf; // DecodePcmu 输出(48k)
        int16_t last_in_sample{0};      // 跨包 Catmull-Rom 插值锚点

        std::shared_ptr<rtc::DataChannel> control_dc; // App→设备 控制通道(inband DataChannel)

        std::atomic<bool> connected{false};
        std::atomic<bool> gathering_complete{false};
        std::atomic<bool> stopping{false};
        std::mutex mutex;     // 保护 track_/pc_ 在 WriteVideo vs Stop 间不竞争
        std::mutex ice_mutex; // 保护 cfg.ice_servers（刷新线程写 vs SetupPeerConnection 读）

        // ICE 候选类型计数（调试用，onLocalCandidate 累加）
        std::atomic<int> count_host{0};
        std::atomic<int> count_srflx{0};
        std::atomic<int> count_relay{0};
        std::atomic<int> count_prflx{0};

        int SetupPeerConnection() {
            // 调试：Info 级看 STUN/gathering/ICE 状态（Verbose 才打每包，过吵）。生产可回 Warning。
            rtc::InitLogger(rtc::LogLevel::Info);

            rtc::Configuration rcfg;
            // 优先用动态 ice_servers（/ice-servers 拉取，含 TURN REST 凭证）；空则退回 yaml 静态
            // stun/turn（p2p 局域网留空 = 仅 host candidate）。刷新线程会改 cfg.ice_servers，拷贝快照。
            std::vector<IceServerCfg> ice_servers_snap;
            {
                std::lock_guard<std::mutex> lock(ice_mutex);
                ice_servers_snap = cfg.ice_servers;
            }
            if (!ice_servers_snap.empty()) {
                for (const auto &srv : ice_servers_snap) {
                    for (const auto &url : srv.urls) {
                        rtc::IceServer ice(url); // IceServer(string) 解析 stun/turn/turns URL
                        if (!srv.username.empty()) ice.username = srv.username;
                        if (!srv.credential.empty()) ice.password = srv.credential;
                        rcfg.iceServers.push_back(std::move(ice));
                    }
                }
                LOGI("[%s] 用动态 ice_servers，共 %zu 条", kTag, rcfg.iceServers.size());
            } else if (!cfg.stun_url.empty() || !cfg.turn_url.empty()) {
                if (!cfg.stun_url.empty()) {
                    rcfg.iceServers.emplace_back(cfg.stun_url);
                }
                if (!cfg.turn_url.empty()) {
                    auto parse_host_port = [](const std::string &url) -> std::pair<std::string, uint16_t> {
                        std::string host = url;
                        uint16_t port = 3478;
                        auto colon = url.rfind(':');
                        if (colon != std::string::npos) {
                            host = url.substr(0, colon);
                            port = static_cast<uint16_t>(std::stoi(url.substr(colon + 1)));
                        }
                        return {host, port};
                    };
                    std::string turn_host = cfg.turn_url;
                    uint16_t turn_port = 3478;
                    if (turn_host.find("turn:") == 0) turn_host = turn_host.substr(5);
                    if (turn_host.find("turns:") == 0) turn_host = turn_host.substr(6);
                    auto hp = parse_host_port(turn_host);
                    turn_host = hp.first;
                    turn_port = hp.second;
                    rcfg.iceServers.emplace_back(rtc::IceServer(turn_host, turn_port,
                                                                cfg.turn_username, cfg.turn_credential));
                }
            }

            pc = std::make_shared<rtc::PeerConnection>(rcfg);
            if (!pc) return -1;

            pc->onStateChange([this](rtc::PeerConnection::State state) {
                if (stopping.load()) return;
                LOGI("[%s] PC state=%d", kTag, static_cast<int>(state));
                switch (state) {
                case rtc::PeerConnection::State::Connected: {
                    connected.store(true);
                    // 连接成功时打印 ICE 候选汇总（host/srflx/relay 各多少），辅助诊断最终选路。
                    int n_host = count_host.load();
                    int n_srflx = count_srflx.load();
                    int n_relay = count_relay.load();
                    int n_prflx = count_prflx.load();
                    // 从 localDescription SDP 中提取远端候选类型（viewer 发来的 candidate 在 remote SDP 的 a=candidate 行）。
                    std::string remote_cand_types;
                    if (pc && pc->remoteDescription()) {
                        std::string sdp = std::string(*pc->remoteDescription());
                        std::string marker = "typ ";
                        for (size_t pos = 0; (pos = sdp.find(marker, pos)) != std::string::npos;) {
                            if (pos + marker.size() + 4 < sdp.size()) {
                                if (!remote_cand_types.empty()) remote_cand_types += "/";
                                remote_cand_types += sdp.substr(pos + marker.size(), 4);
                                // 截取到非字母字符（空格/\r/n）
                                for (size_t e = pos + marker.size(); e < sdp.size() && isalpha(sdp[e]); ++e);
                            }
                            pos += marker.size();
                        }
                    }
                    LOGI("[%s] ICE 连接成功: 本端 host=%d srflx=%d relay=%d prflx=%d | 远端候选类型=[%s]",
                         kTag, n_host, n_srflx, n_relay, n_prflx, remote_cand_types.c_str());
                    if (cb.on_connected) cb.on_connected();
                    break;
                }
                case rtc::PeerConnection::State::Disconnected:
                case rtc::PeerConnection::State::Failed:
                case rtc::PeerConnection::State::Closed:
                    connected.store(false);
                    if (cb.on_disconnected) cb.on_disconnected();
                    break;
                default:
                    break;
                }
            });

            // 收到远端 offer 后，libdatachannel 自动 reciprocate 远端 video m-line
            // 并触发 onTrack 回调。在此回调中配置 H264 编解码参数和 RTCP 处理链。
            // 不能在 Start 时 addTrack——因为本地 track 的 mid 必须和远端 offer 匹配，
            // 否则 answer 中 m-line 顺序与 offer 不一致，浏览器会拒绝。
            pc->onTrack([this](std::shared_ptr<rtc::Track> incoming_track) {
                if (stopping.load()) return;
                std::string kind = incoming_track->description().type();

                // —— audio 分支:下行音频(web 麦克风→设备喇叭),PCMU/8000 ——
                if (kind == "audio") {
                    // 从 reciprocated track 的 RtpMap 提取 PCMU(浏览器经 setCodecPreferences
                    // 强制 PCMU,reciprocate 复制了 PT 编号)。未命中说明 web 端未强制 PCMU,忽略。
                    bool has_pcmu = false;
                    const auto &adesc = incoming_track->description();
                    for (int pt : adesc.payloadTypes()) {
                        auto *rm = adesc.rtpMap(pt);
                        if (rm && rm->format.find("PCMU") != std::string::npos) {
                            has_pcmu = true;
                            break;
                        }
                    }
                    if (!has_pcmu) {
                        LOGW("[%s] audio 无 PCMU codec,忽略(web 端需 setCodecPreferences=PCMU)", kTag);
                        return;
                    }
                    // PCMU depacketizer:去 RTP 头(含 CSRC+扩展头)→ onFrame 拿纯 μ-law payload。
                    incoming_track->setMediaHandler(std::make_shared<rtc::PCMURtpDepacketizer>());
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        audio_track = incoming_track;
                    }
                    LOGI("[%s] reciprocated audio track, mid=%s (PCMU/8000)", kTag,
                         incoming_track->mid().c_str());

                    // onFrame:μ-law→S16 + 8k→48k Catmull-Rom 三次插值 → OnDownstreamAudio。
                    // 在 libdatachannel 收线程触发,须非阻塞(下游 EnqueuePcm 是入队设计)。
                    incoming_track->onFrame([this](rtc::binary data, rtc::FrameInfo /*info*/) {
                        if (stopping.load() || data.empty() || !cb.on_downstream_audio) return;
                        const uint8_t *u = reinterpret_cast<const uint8_t *>(data.data());
                        const size_t n_in = data.size(); // μ-law 字节数 = 8k 样本数
                        pcm48_buf.assign(n_in * kAudioUpRatio, 0);
                        DecodePcmu(u, n_in, pcm48_buf.data(), &last_in_sample);
                        AudioFrame frame;
                        frame.pcm = pcm48_buf.data();
                        frame.sample_count = pcm48_buf.size();
                        frame.sample_rate = 48000;
                        frame.channels = 1;
                        cb.on_downstream_audio(frame);
                    });
                    return;
                }

                if (kind != "video") return;

                LOGI("[%s] reciprocated video track, mid=%s", kTag,
                     incoming_track->mid().c_str());

                auto desc = incoming_track->description();

                // 从 reciprocated track 的 RtpMap 中提取远端协商的 H264 payload type。
                // reciprocate() 复制了远端 offer 的 RtpMap（含 PT 编号），
                // RTP 打包必须用协商好的 PT，否则浏览器会因 PT 不匹配丢弃所有包。
                int negotiated_pt = kH264PayloadType;
                for (int pt : desc.payloadTypes()) {
                    auto *rm = desc.rtpMap(pt);
                    if (rm && rm->format.find("H264") != std::string::npos) {
                        negotiated_pt = pt;
                        LOGI("[%s] negotiated H264 PT=%d from remote offer", kTag, negotiated_pt);
                        break;
                    }
                }

                desc.addSSRC(kVideoSsrc, kCname, kMsid, kTrackId);
                incoming_track->setDescription(std::move(desc));

                track = incoming_track;

                rtp_config = std::make_shared<rtc::RtpPacketizationConfig>(
                    kVideoSsrc, kCname, negotiated_pt, rtc::H264RtpPacketizer::ClockRate);

                // NALU 分隔符用 StartSequence（Annex B 00 00 00 01 / 00 00 01）。
                // 编码器输出的是 Annex B 字节流，H264RtpPacketizer 在 StartSequence
                // 模式下能正确扫描 NALU 边界并逐个 RTP 打包。
                // 注意：Length 模式期望输入为 AVCC 格式（4 字节大端长度前缀），
                // 传入 Annex B 数据会导致 NALU 切分完全错误。
                auto packetizer = std::make_shared<rtc::H264RtpPacketizer>(
                    rtc::NalUnit::Separator::StartSequence, rtp_config);

                auto sr = std::make_shared<rtc::RtcpSrReporter>(rtp_config);
                packetizer->addToChain(sr);
                auto nack = std::make_shared<rtc::RtcpNackResponder>();
                packetizer->addToChain(nack);

                auto pli = std::make_shared<rtc::PliHandler>([this]() {
                    if (stopping.load()) return;
                    LOGI("[%s] PLI received, requesting key frame", kTag);
                    if (cb.on_request_key_frame) cb.on_request_key_frame();
                });
                packetizer->addToChain(pli);

                auto remb = std::make_shared<rtc::RembHandler>([this](unsigned int bitrate) {
                    if (stopping.load()) return;
                    LOGI("[%s] REMB received, target_bitrate=%u bps", kTag, bitrate);
                    if (cb.on_target_bitrate) cb.on_target_bitrate(static_cast<int>(bitrate));
                });
                packetizer->addToChain(remb);

                track->setMediaHandler(packetizer);
            });

            // App→设备 控制通道：浏览器 createDataChannel("control") 触发 onDataChannel，
            // libdatachannel 自动在 answer 里加 m=application。收到的字符串消息透传给上层
            // (厂商中立层不解析语义)。在 libdatachannel 内部线程触发，须非阻塞。
            pc->onDataChannel([this](std::shared_ptr<rtc::DataChannel> dc) {
                if (stopping.load()) return;
                LOGI("[%s] DataChannel opened, label=%s", kTag, dc->label().c_str());
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    control_dc = dc;
                }
                dc->onMessage([this](std::variant<rtc::binary, std::string> data) {
                    if (stopping.load()) return;
                    if (std::holds_alternative<std::string>(data)) {
                        std::string msg = std::get<std::string>(std::move(data));
                        if (cb.on_control_message) cb.on_control_message(msg);
                    }
                });
            });

            pc->onGatheringStateChange([this](rtc::PeerConnection::GatheringState state) {
                if (stopping.load()) return;
                if (state == rtc::PeerConnection::GatheringState::Complete) {
                    gathering_complete.store(true);
                    // gathering 完成时汇总各类型候选数量，判断 srflx/relay 是否已 gather 到。
                    int n_host = count_host.load();
                    int n_srflx = count_srflx.load();
                    int n_relay = count_relay.load();
                    int n_prflx = count_prflx.load();
                    LOGI("[%s] ICE gathering complete: host=%d srflx=%d relay=%d prflx=%d%s%s",
                         kTag, n_host, n_srflx, n_relay, n_prflx,
                         n_srflx ? "" : " ⚠️ 无 srflx（STUN 可能不通）",
                         n_relay ? "" : " ⚠️ 无 relay（TURN 可能不通）");
                }
            });

            // 调试：逐条打印 local candidate（含类型 host/srflx/relay）——跨网能否打洞的关键证据。
            // 跨网必须有 srflx；只有 host 说明 STUN 没通或被 10s 超时截断。
            // Trickle ICE: 若 on_local_candidate 回调已设置(跨网 self_webrtc 后端),
            // 通过信令通道转发本端候选到对端,使 ICE 候选尽早可用(不等 TURN gathering 完成)。
            // 转发在 libdatachannel 内部线程触发,目标函数(CloudSignaler::SendCandidate)内部加锁。
            pc->onLocalCandidate([this](rtc::Candidate c) {
                if (stopping.load()) return;
                const char *typ = "?";
                switch (c.type()) {
                case rtc::Candidate::Type::Host:
                    typ = "host";
                    count_host++;
                    break;
                case rtc::Candidate::Type::ServerReflexive:
                    typ = "srflx";
                    count_srflx++;
                    break;
                case rtc::Candidate::Type::PeerReflexive:
                    typ = "prflx";
                    count_prflx++;
                    break;
                case rtc::Candidate::Type::Relayed:
                    typ = "relay";
                    count_relay++;
                    break;
                default: break;
                }
                LOGI("[%s] local candidate [%s]: %s", kTag, typ, std::string(c).c_str());
                // Trickle ICE: 转发本端候选到对端(仅在 self_webrtc 后端设置此回调时)。
                if (cb.on_local_candidate) {
                    cb.on_local_candidate(std::string(c), c.mid());
                }
            });

            return 0;
        }
    };

    WebRtcSession::WebRtcSession() = default;
    WebRtcSession::~WebRtcSession() { Stop(); }

    int WebRtcSession::Start(const WebRtcCfg &cfg, Callbacks cb) {
        if (impl_) return 0;
        impl_ = std::make_unique<Impl>();
        impl_->cfg = cfg;
        impl_->cb = std::move(cb);
        int ret = impl_->SetupPeerConnection();
        if (ret != 0) {
            LOGE("[%s] SetupPeerConnection failed: %d", kTag, ret);
            impl_.reset();
            return ret;
        }
        LOGI("[%s] Start OK (host-only ICE, H264 PT=%d ssrc=%u)", kTag, kH264PayloadType,
             kVideoSsrc);
        return 0;
    }

    void WebRtcSession::Stop() {
        if (!impl_) return;
        impl_->stopping.store(true);

        std::lock_guard<std::mutex> lock(impl_->mutex);
        // 顺序：先清回调（防止 close 触发回调访问已释放对象）→ close → 释放
        if (impl_->track) impl_->track->close();
        if (impl_->audio_track) impl_->audio_track->close();
        if (impl_->control_dc) impl_->control_dc->close();
        if (impl_->pc) {
            impl_->pc->resetCallbacks();
            impl_->pc->close();
        }
        impl_->track.reset();
        impl_->audio_track.reset();
        impl_->control_dc.reset();
        impl_->last_in_sample = 0;
        impl_->pc.reset();
        impl_->rtp_config.reset();
        impl_->connected.store(false);
        impl_.reset();
        LOGI("[%s] Stop OK", kTag);
    }

    bool WebRtcSession::IsConnected() const {
        return impl_ && impl_->connected.load();
    }

    int WebRtcSession::SetRemoteOfferAndWaitAnswer(const std::string &sdp_offer,
                                                   std::string *sdp_answer) {
        if (!impl_ || !sdp_answer) return -1;

        // 如果 PC 已有远端描述（之前连接过），libjuice 不支持 ICE restart，
        // 必须销毁旧 PC 并重建，否则 juice_set_remote_description 返回失败。
        if (impl_->pc && impl_->pc->remoteDescription().has_value()) {
            LOGI("[%s] PC 已有远端描述，重建 PeerConnection 以接受新 offer", kTag);
            if (impl_->track) impl_->track->close();
            if (impl_->audio_track) impl_->audio_track->close();
            if (impl_->control_dc) impl_->control_dc->close();
            if (impl_->pc) {
                impl_->pc->resetCallbacks();
                impl_->pc->close();
            }
            impl_->track.reset();
            impl_->audio_track.reset();
            impl_->control_dc.reset();
            impl_->last_in_sample = 0;
            impl_->pc.reset();
            impl_->rtp_config.reset();
            impl_->connected.store(false);

            int ret = impl_->SetupPeerConnection();
            if (ret != 0) {
                LOGE("[%s] 重建 PeerConnection 失败: %d", kTag, ret);
                return -2;
            }
        }

        if (!impl_->pc) return -1;

        impl_->gathering_complete.store(false);

        try {
            rtc::Description remote(sdp_offer, std::string("offer"));
            impl_->pc->setRemoteDescription(remote);
        } catch (const std::exception &e) {
            LOGE("[%s] SDP 协商异常: %s", kTag, e.what());
            return -3;
        }

        // Trickle ICE:短暂等待 host 候选建立后即返回 answer,不等 TURN gathering 完成。
        // 后续 srflx/relay 候选通过 on_local_candidate 回调经信令通道转发到对端。
        // 这样 viewer 可以尽早开始 srflx↔srflx 连通性检查,提高 P2P 打洞成功率。
        // 等待 500ms 让 libdatachannel ICE agent 初始化并完成基本候选收集(host)。
        // 若 cb.on_local_candidate 未设置(p2p 后端),退化为原行为:等待 gathering 完成。
        if (impl_->cb.on_local_candidate) {
            // self_webrtc 后端: trickle ICE,等待短时间即返回 answer
            for (int i = 0; i < 5; ++i) {
                if (impl_->gathering_complete.load()) break;
                if (impl_->stopping.load()) return -4;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            // 即使 gathering 未完成也返回当前 localDescription(仅含 host 候选,可能还无 srflx/relay)
            LOGI("[%s] ICE gathering 快速返回(trickle mode), complete=%d", kTag,
                 impl_->gathering_complete.load() ? 1 : 0);
        } else {
            // p2p 后端: vanilla ICE,等待 gathering 完整(含 TURN ALLOCATE),最长达 30s
            for (int i = 0; i < 300; ++i) {
                if (impl_->gathering_complete.load()) break;
                if (impl_->stopping.load()) return -4;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            if (!impl_->gathering_complete.load()) {
                LOGW("[%s] ICE gathering 30s 未完成，用当前 localDescription 兜底返回", kTag);
            }
        }

        auto desc = impl_->pc->localDescription();
        if (!desc.has_value()) {
            LOGE("[%s] localDescription 为空", kTag);
            return -5;
        }
        *sdp_answer = std::string(*desc);
        LOGI("[%s] answer 协商完成, len=%zu", kTag, sdp_answer->size());
        return 0;
    }

    int WebRtcSession::AddRemoteCandidate(const std::string &candidate,
                                          const std::string &mid) {
        if (!impl_) return -1;
        if (impl_->stopping.load()) return -2;
        // 与 Stop（持有 mutex 关闭 pc）/ WriteVideo 互斥，避免 pc 竞争。
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (!impl_->pc) return -3;
        LOGI("[%s] add remote candidate mid=%s: %s", kTag, mid.c_str(), candidate.c_str());
        try {
            impl_->pc->addRemoteCandidate(rtc::Candidate(candidate, mid));
        } catch (const std::exception &e) {
            LOGE("[%s] addRemoteCandidate 异常: %s", kTag, e.what());
            return -4;
        }
        return 0;
    }

    int WebRtcSession::UpdateIceServers(const std::vector<IceServerCfg> &servers) {
        if (!impl_) return -1;
        std::lock_guard<std::mutex> lock(impl_->ice_mutex);
        impl_->cfg.ice_servers = servers;
        LOGI("[%s] UpdateIceServers: %zu 条（下次 PC 重建生效）", kTag, servers.size());
        return 0;
    }

    int WebRtcSession::WriteVideo(const VideoPacket &pkt) {
        if (!impl_ || !impl_->track) return -1;
        if (!impl_->connected.load()) return -2;

        static std::atomic<int> wv_count{0};
        int n = wv_count.fetch_add(1);
        if (n < 5) LOGI("[WriteVideo#%d] in len=%zu key=%d", n, pkt.len, pkt.is_key_frame);

        std::lock_guard<std::mutex> lock(impl_->mutex);
        rtc::FrameInfo info(
            std::chrono::duration<double, std::micro>(static_cast<double>(pkt.pts_us)));
        info.isKeyFrame = pkt.is_key_frame;
        if (n < 5) LOGI("[WriteVideo#%d] before sendFrame", n);
        // ⚠️ try/catch 必备：viewer 断开时 PC/track 关闭，sendFrame 会抛 "Track is not open"
        // （connected_ 检查到 sendFrame 间存在 TOCTOU）。不捕获会 std::terminate 杀进程。
        try {
            impl_->track->sendFrame(
                reinterpret_cast<const rtc::byte *>(pkt.data), pkt.len, info);
        } catch (const std::exception &e) {
            LOGW("[%s] sendFrame 异常: %s（track 可能已关闭，等 PC 重建）", kTag, e.what());
            return -3;
        }
        if (n < 5) LOGI("[WriteVideo#%d] after sendFrame", n);
        return 0;
    }

} // namespace remote_stream