/**
 * @file agora_transport.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 声网 RTSA SDK 传输后端。实现厂商中立的 StreamTransport 接口，
 *        负责初始化、频道加入/离开与视频帧发送；下行音频/码率/关键帧反馈经
 *        StreamTransportListener 回调上层。
 *
 *        所有 agora_rtc_* / connection_id_t 等 SDK 符号仅存在于本文件与 .cpp 内，
 *        不泄漏到 stream_transport.h 接口。C-API 回调无 user-data 指针，故用
 *        connection_id_t → AggoraTransport* 的静态映射在桥接函数里查回 this。
 * @version 0.1
 * @date 2026-06-29
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <atomic>

#include "agora_rtc_api.h"
#include "stream_transport.h"
#include "transport_config.h" // AgoraCfg（头文件自包含）

namespace remote_stream {

    class AgoraTransport : public StreamTransport {
    public:
        AgoraTransport();
        ~AgoraTransport();

        int Init(const TransportConfig &cfg, StreamTransportListener *listener) override;
        void Fini() override;
        bool IsConnected() const override;
        int SendVideo(const VideoPacket &pkt) override;
        int UpdateToken(const std::string &new_token) override; // 静默续期（不重启连接）

        // Agora C-API 回调入口（C 桥接函数按 conn_id 查表后分发到这里）
        void OnJoinChannelSuccess(connection_id_t conn_id, uint32_t uid, int elapsed_ms);
        void OnReconnecting(connection_id_t conn_id);
        void OnConnectionLost(connection_id_t conn_id);
        void OnRejoinChannelSuccess(connection_id_t conn_id, uint32_t uid, int elapsed_ms);
        // 观看者加入/离开：驱动 IsConnected（有 viewer 才推流，对齐 P2P/KVS/自研）
        void OnUserJoined(connection_id_t conn_id, uint32_t uid);
        void OnUserOffline(connection_id_t conn_id, uint32_t uid, int reason);
        void OnError(connection_id_t conn_id, int code, const char *msg);
        void OnTargetBitrateChanged(connection_id_t conn_id, uint32_t target_bps);
        void OnKeyFrameGenReq(connection_id_t conn_id, uint32_t uid, video_stream_type_e stream_type);
        // SDK 每 ~2s 上报一次连接统计(码率/lastmile 延迟/用户数)——性能基准测量用
        void OnRtcStats(connection_id_t conn_id, rtc_stats_t stats);
        void OnAudioData(connection_id_t conn_id, uint32_t uid, uint16_t sent_ts,
                         const void *data, size_t len, const audio_frame_info_t *info);
        void OnLicenseValidationFailure(connection_id_t conn_id, int error);
        // token 过期前 30s 触发 → 静默 renew（避免 ERR_TOKEN_EXPIRED 断流）
        void OnTokenPrivilegeWillExpire(connection_id_t conn_id, const char *token);

        // RTM 回调入口（C 桥接函数按 g_rtm_instance 查回 this；RTM 是进程级单例、回调无 conn_id）
        // on_rtm_data 收到 Web 端跨网遥控指令 → OnControlMessage（仅透传字符串，无业务语义）
        void OnRtmEvent(const char *rtm_uid, rtm_event_type_e event, rtm_err_code_e err);
        void OnRtmData(const char *rtm_uid, const void *msg, size_t len);

    private:
        int JoinChannel(const AgoraCfg &agora);
        void RegisterConn();
        void UnregisterConn();
        // 观众入房信令 {"type":"viewer_join"}（Web 端 RTM 发）：实时触发按需 join（省 RTC 频道常驻费）。
        // 命中返回 true（已消费，不透传控制通道）。
        bool HandleViewerJoinSignal(const std::string &msg);
        // viewer_join 后若未在频道 → 独立线程 JoinChannel（SDK 回调线程不能直接调，防自死锁）
        void RequestJoinChannel();
        // viewer 全离开 → 去抖登记，独立线程执行 leaveChannel（省费：无观众不在频道内）
        void ScheduleLeaveChannel(int64_t delay_ms);
        void LeaveChannelNow();
        // RTM login（频道加入/重连成功后调）。login 异步，成功由 OnRtmEvent(LOGIN) 标记。
        void LoginRtm();

        connection_id_t conn_id_{CONNECTION_ID_INVALID};
        std::atomic<bool> joined_{false};             // 频道连接状态（join/rejoin→true；reconnecting/lost/leave→false）
        std::atomic<int> viewer_count_{0};            // 频道内观看者数；IsConnected = joined_ && viewer_count_>0
        std::atomic<bool> notified_connected_{false}; // 上次通知 listener 的连接态（边沿去抖）
        void UpdateNotify();                          // 据 joined_ && viewer_count_>0 边沿触发 OnConnected/OnDisconnected
        bool inited_{false};
        StreamTransportListener *listener_{nullptr};

        // 下行音频 PCM 参数（用于填充 OnDownstreamAudio 的 AudioFrame）
        int audio_sample_rate_{48000};
        int audio_channels_{1};

        // on_audio_data 统计（节流日志/诊断用）
        uint64_t audio_frame_count_{0};
        uint64_t non_pcm_count_{0}; // 收到但非 PCM 的帧数

        // —— RTM 遥控通道（Web→设备跨网遥控）——
        std::string rtm_uid_; // 从 AgoraCfg 拷贝（RTM 回调无 conn_id，login 需要持有）
        std::string rtm_token_;
        bool rtm_logged_in_{false}; // on_rtm_event LOGIN OK 后才 true；此前 on_rtm_data 不会触发
        agora_rtm_handler_t rtm_handler_{};

        // —— 按需 join（省费）：无 viewer 退频道，viewer_join 信令触发重新 join ——
        AgoraCfg cfg_;                                    // Init 快照（rejoin 用；UpdateToken 同步更新 rtc_token）
        std::atomic<bool> viewer_seen_{false};            // viewer_join 已收（onUserJoined 补报前兜底"有观众"）
        std::atomic<int64_t> viewer_seen_deadline_ms_{0}; // 幽灵回收期限（0=无 viewer_join 挂起）
        std::atomic<int64_t> leave_ts_ms_{0};             // 离开频道去抖登记时刻（0=无挂起）
    };

} // namespace remote_stream
