#pragma once

#include "stream_transport.h"
#include "transport_config.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// KVS SDK 前置声明 —— 避免在头文件中依赖 KVS SDK 的 Include.h
// 完整定义在 kvs_transport.cpp 中通过 #include 引入
// 当 .cpp 中 include 了 KVS SDK Include.h 时，这些类型已有完整定义，
// 不会重复声明（C 允许多次兼容的前置声明/typedef）
extern "C" {

#ifndef __KINESIS_VIDEO_WEBRTC_CLIENT_INCLUDE__
typedef uint32_t STATUS;
typedef unsigned char *PBYTE;
typedef char *PCHAR;
typedef uint64_t SIGNALING_CLIENT_HANDLE;
typedef struct __RtcPeerConnection *PRtcPeerConnection;
typedef struct __RtcRtpTransceiver *PRtcRtpTransceiver;
typedef struct __AwsCredentialProvider *PAwsCredentialProvider;

typedef struct {
    uint32_t version;
    uint32_t flags;
    uint64_t decodingTs;
    uint64_t presentationTs;
    uint64_t duration;
    uint64_t trackId;
    uint32_t index;
    uint32_t size;
    uint8_t *frameData;
} Frame, *PFrame;

typedef enum {
    RTC_PEER_CONNECTION_STATE_NONE = 0,
    RTC_PEER_CONNECTION_STATE_NEW = 1,
    RTC_PEER_CONNECTION_STATE_CONNECTING = 2,
    RTC_PEER_CONNECTION_STATE_CONNECTED = 3,
    RTC_PEER_CONNECTION_STATE_DISCONNECTED = 4,
    RTC_PEER_CONNECTION_STATE_FAILED = 5,
    RTC_PEER_CONNECTION_STATE_CLOSED = 6,
} RTC_PEER_CONNECTION_STATE;

#define INVALID_SIGNALING_CLIENT_HANDLE_VALUE ((SIGNALING_CLIENT_HANDLE)0)
#define FRAME_CURRENT_VERSION 0
#define FRAME_FLAG_NONE 0
#define FRAME_FLAG_KEY_FRAME 1
#define DEFAULT_VIDEO_TRACK_ID 1
#endif

} // extern "C"

namespace remote_stream {

    class KvsTransport : public StreamTransport {
    public:
        KvsTransport();
        ~KvsTransport();

        int Init(const TransportConfig &cfg, StreamTransportListener *listener) override;
        void Fini() override;
        bool IsConnected() const override;
        int SendVideo(const VideoPacket &pkt) override;

    private:
        int InitSignaling(const KvsCfg &kvs);
        int ConnectSignaling();
        int CreatePeerConnection(const KvsCfg &kvs);
        // 下行音频(PCMU/μ-law)收帧回调:μ-law→S16 + 8k→48k Catmull-Rom 重采样 → OnDownstreamAudio。
        // 共用实现见 transport/webrtc/audio_decode.h。在 KVS SDK 收线程触发,须非阻塞。
        void HandleDownstreamPcmu(const uint8_t *data, uint32_t size);
        int HandleSdpOffer(const std::string &sdp_offer);
        int SendSdpAnswer(const std::string &peer_client_id);
        int SendIceCandidate(PCHAR candidate_sdp);
        // 实际把 candidate 通过信令发出（无缓冲逻辑）。SendIceCandidate 在 answer 未发出时
        // 把 candidate 入队，answer 发出后由 SendSdpAnswer 调本函数统一 flush。
        int DoSendIceCandidate(const std::string &candidate);

        // 统一的"viewer 断开"处理：幂等。断开时销毁 PeerConnection（释放 TURN/SRTP，
        // 下个 viewer 拿全新 pc），保留 signaling_handle_ 以接受新 viewer。
        // 由 ICE 状态回调(DISCONNECTED/FAILED/CLOSED)和 WatchdogLoop 共同汇入此处。
        void HandleDisconnect();
        // 应用层心跳看门狗：KVS SDK 的 master ICE agent 用 fire-and-forget STUN keepalive，
        // 不积极检测对端丢失，viewer 关页后状态回调可能不/慢触发 DISCONNECTED。
        // 此处轮询 rtcPeerConnectionGetMetrics 的 lastPacketReceivedTimestamp，长时间
        // 不推进即判定 viewer 已走，主动 HandleDisconnect。
        void WatchdogLoop();
        // 取当前 steady_clock 毫秒时间戳（单调，与系统墙钟无关）
        static int64_t NowMs();

        // connected_ 跨线程访问（信令回调线程写、推流线程/IsConnected 读、Fini 写）→ atomic。
        // inited_/signaling_connected_ 仅在主线程（Init/Fini）访问，保持普通 bool。
        mutable std::atomic<bool> connected_{false};
        bool inited_{false};
        bool signaling_connected_{false};
        StreamTransportListener *listener_{nullptr};

        SIGNALING_CLIENT_HANDLE signaling_handle_{INVALID_SIGNALING_CLIENT_HANDLE_VALUE};
        PRtcPeerConnection pc_{nullptr};
        PRtcRtpTransceiver video_transceiver_{nullptr};
        PRtcRtpTransceiver audio_transceiver_{nullptr}; // RECVONLY 下行音频(PCMU/μ-law)
        PAwsCredentialProvider cred_provider_{nullptr}; // 需在 freeSignalingClient 之后释放
        // cred_provider_ 的创建来源：静态 AKSK(createStaticCredentialProvider) 与
        // IoT 证书(createLwsIotCredentialProvider) 释放 API 不同，必须配对 free。
        bool cred_provider_is_iot_{false};
        // 按创建来源配对释放凭证 provider
        void FreeCredentialProvider();

        // 下行音频解码复用缓冲(避免收帧每包 malloc;仅 KVS SDK 收线程访问,无需加锁——
        // 同 webrtc_session onFrame 设计)。last_in_sample_ 为 Catmull-Rom 插值锚点。
        std::vector<int16_t> pcm48_buf_; // DecodePcmu 输出(48k)
        int16_t last_in_sample_{0};

        int target_bitrate_bps_{1000000};
        int initial_bitrate_bps_{1000000}; // 配置的起始码率（新 viewer 连接时复位目标码率用）
        int congest_streak_{0}; // 连续判定拥塞次数（TWCC 反馈经 500ms 节流后累计）
        uint64_t last_bitrate_adjust_ms_{0};
        uint32_t frame_index_{0};

        // BWE 回调里累积 txBytes 差分 + 墙钟差 → tx 码率,每 ~2s 日志一次(性能测量)
        uint64_t prev_bwe_tx_bytes_{0};
        int64_t last_bwe_log_ms_{0};

        KvsCfg kvs_cfg_;
        std::string peer_client_id_;
        // createAnswer 产出的完整 RtcSessionDescriptionInit（含 version/useTrickleIce）。
        // 必须原样传给 serializeSessionDescriptionInit——之前只存 sdp 字符串、在
        // SendSdpAnswer 里 new {} 再手填 type+sdp 会丢 version/useTrickleIce，导致
        // 间歇性 STATUS_INVALID_ARG(0x5)、answer 发不出、web viewer 永远卡在 connecting。
        // 用 opaque storage 避免头文件依赖 KVS SDK；.cpp 里 static_assert 校验容量。
        static constexpr size_t kAnswerDescStorageSize = 25600; // >= sizeof(RtcSessionDescriptionInit)
        alignas(void *) uint8_t answer_desc_storage_[kAnswerDescStorageSize]{};
        bool answer_desc_valid_{false};
        // candidate 必须在 SDP answer 之后发，否则浏览器 addIceCandidate 会抢在
        // setRemoteDescription 之前抛 InvalidStateError: remote description was null。
        // answer_sent_=false 期间，SendIceCandidate 把 candidate 暂存进 pending_ice_candidates_，
        // SendSdpAnswer 成功后置 answer_sent_=true 并 flush。
        bool answer_sent_{false};
        std::vector<std::string> pending_ice_candidates_;
        // 远端(viewer)ICE candidate 缓冲：单 pc 架构下 viewer 切换窗口（旧 pc 已 detach、
        // 新 pc 未建或尚未 setRemoteDescription）期间到达的对端 candidate 会丢失/加到错对象
        // → 新 pc 缺远端候选 → 0x5a00000d NO_CONNECTED_CANDIDATE_PAIR。setRemoteDescription
        // 成功后由 HandleSdpOffer flush。（pending_ice_candidates_ 是本端发出方向的缓冲，方向相反）
        bool remote_desc_set_{false};
        std::vector<std::string> pending_remote_candidates_;
        std::mutex mutex_;

        // KVS SDK 结构体通过 opaque storage 存储，避免头文件依赖
        // 实际类型: SignalingClientInfo, ChannelInfo, SignalingClientCallbacks
        static constexpr size_t kSignalingStorageSize = 512;
        alignas(void *) uint8_t signaling_info_storage_[kSignalingStorageSize]{};
        alignas(void *) uint8_t channel_info_storage_[kSignalingStorageSize]{};
        alignas(void *) uint8_t signaling_callbacks_storage_[kSignalingStorageSize]{};

        // —— viewer 心跳看门狗 —— last_recv_* 跨看门狗线程与信令回调线程(CONNECTED 处种值)访问，须 atomic
        std::thread watchdog_;
        std::atomic<bool> watchdog_running_{false};
        std::condition_variable watchdog_cv_;         // Fini 时即时唤醒
        std::mutex watchdog_mtx_;                     // 配合 watchdog_cv_
        std::atomic<int64_t> last_recv_change_ms_{0}; // CONNECTED 时种的兜底基线（steady_clock ms）
        // viewer 心跳：TWCC/BWE 反馈到达时刻。viewer 一关就停 → 比收包时间戳更直接的存活信号。
        std::atomic<int64_t> last_viewer_fb_ms_{0};
        // PeerConnection 世代：CreatePeerConnection 递增；HandleDisconnect 入口比对，若期间
        // 来了新 offer（世代变了）则放弃这次过期拆除，避免误杀新 pc。
        std::atomic<uint64_t> pc_generation_{0};
        // pc_ 的异步释放：HandleDisconnect（可能在 SDK 状态回调线程触发）只置此标志，
        // 由看门狗线程（自己的线程，freePeerConnection join ICE/DTLS 线程不会自连接死锁）
        // 或下个 offer 的 CreatePeerConnection（信令线程，同样安全）真正 free。
        // ⚠️ 绝不能在 ICE/DTLS 状态回调里直接 freePeerConnection——会 join 自己所在线程→死锁，
        //    实测导致后续 offer 的 CreatePeerConnection 永久阻塞、重连失败。
        std::atomic<bool> teardown_pending_{false};
        std::atomic<uint64_t> teardown_gen_{0};      // 标记待释放的 pc 世代
        static constexpr int kWatchdogPollMs = 2000; // 轮询 metrics 间隔
        static constexpr int kViewerLossMs = 12000;  // 无媒体收包超时 → viewer 走了
    };

} // namespace remote_stream