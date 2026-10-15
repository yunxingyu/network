/**
 * @file webrtc_session.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief libdatachannel PeerConnection 封装。PImpl 隔离——头文件不依赖 rtc.hpp，
 *        满足"抽象层头不得 include WebRTC SDK 头"的红线（本文件仅含 C++ 标准类型）。
 *        设计为 answerer 角色：App 发 offer → 设备吸收 → 等 ICE gathering complete →
 *        返回含全部 local candidate 的完整 answer（vanilla ICE，一次往返，无 trickle）。
 * @version 0.1
 * @date 2026-07-06
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "stream_transport.h" // VideoPacket
#include "transport_config.h" // WebRtcCfg

namespace remote_stream {

    /**
     * @brief 单路 WebRTC 媒体会话。P2pTransport / SelfWebRtcTransport 共用。
     *
     * 线程契约：
     *   - WriteVideo 由推流线程调；SetRemoteOfferAndWaitAnswer / Stop 由信令线程调；
     *     IsConnected 跨线程读 → 内部加锁 + atomic。
     *   - 回调（on_connected 等）在 libdatachannel 内部线程触发，必须非阻塞（上层原子置位/入队）。
     */
    class WebRtcSession {
    public:
        struct Callbacks {
            std::function<void()> on_connected;             // PC 进入 Connected → 上层放开 RunLoop gating
            std::function<void()> on_disconnected;          // PC 断开/失败
            std::function<void()> on_request_key_frame;     // PLI 请求关键帧 → 编码器 RequestIDR
            std::function<void(int bps)> on_target_bitrate; // REMB 带宽估计 → 编码器 SetBitrate
            // 下行音频(App 麦克风→设备喇叭):PCMU 解码+重采样后的 48k/1ch S16 PCM。
            // 在 libdatachannel 内部线程触发,须非阻塞(下游 AudioPlayer::EnqueuePcm 是入队设计)。
            std::function<void(const AudioFrame &)> on_downstream_audio;
            // 下行控制消息(App→设备,经 DataChannel 的字符串消息)。
            // 同样在 libdatachannel 内部线程触发,须非阻塞。
            std::function<void(const std::string &)> on_control_message;
            // Trickle ICE:本端候选收集到后回调(candidate 行正文, sdpMid)。
            // 由 onLocalCandidate 在 libdatachannel 内部线程触发,上层(信号器)快速转发到对端。
            // 仅 self_webrtc 后端使用; p2p 后端不设此回调(vanilla answer 已含全部候选)。
            std::function<void(const std::string &candidate, const std::string &mid)> on_local_candidate;
        };

        WebRtcSession();
        ~WebRtcSession();

        WebRtcSession(const WebRtcSession &) = delete;
        WebRtcSession &operator=(const WebRtcSession &) = delete;

        /// 创建 PC + 加 H264 sendonly video track。ice_servers 为空则仅 host candidate（局域网）。
        int Start(const WebRtcCfg &cfg, Callbacks cb);

        /// 停止并释放 PC（幂等）。
        void Stop();

        /// 吸收远端 offer（vanilla，含 candidate），等 ICE gathering complete 后回填完整
        /// answer（含全部 local candidate）。一次往返，无需 trickle 异步交互。
        /// @return 0 成功；负数失败
        int SetRemoteOfferAndWaitAnswer(const std::string &sdp_offer,
                                        std::string *sdp_answer);

        /// 添加远端 trickle candidate（self_webrtc 跨网用；p2p 局域网一次往返不调）。
        /// candidate 为 "candidate:..." 行正文，mid 为 sdpMid。在信令线程调，内部加锁。
        /// @return 0 成功；负数失败/未初始化
        int AddRemoteCandidate(const std::string &candidate, const std::string &mid);

        /// 更新 ICE servers（TURN 凭证周期刷新用）。下一次 PC 重建（SetRemoteOfferAndWaitAnswer
        /// 内部）读取最新值。线程安全。@return 0 成功；负数未初始化
        int UpdateIceServers(const std::vector<IceServerCfg> &servers);

        /// 是否有可推流的对端（PC 进入 Connected）。RunLoop 用它 gating。
        bool IsConnected() const;

        /// 发送一帧 H264（Annex B byte stream，编码器原样输出）。内部 RTP 打包 + SRTP。
        /// @return 0 成功；负数未连接/失败
        int WriteVideo(const VideoPacket &pkt);

    private:
        class Impl;
        std::unique_ptr<Impl> impl_;
    };

} // namespace remote_stream