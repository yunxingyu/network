// KVS WebRTC C SDK 完整头文件 —— 必须在 kvs_transport.h 之前引入
// 这样 __KINESIS_VIDEO_WEBRTC_CLIENT_INCLUDE__ 宏已定义，
// kvs_transport.h 中的前置声明会被跳过，避免重复定义
#include <com/amazonaws/kinesis/video/webrtcclient/Include.h>

#include "control_channel.h"
#include "credential_provider.h"
#include "kvs_config.h"
#include "kvs_transport.h"
#include "ld_log.h"
#include "registry/stream_transport_registry.h"
#include "transport/webrtc/audio_decode.h" // header-only（inline），不依赖 WebRTC 后端编译
#include "transport_backend.h"
#if defined(RS_ENABLE_TRANSPORT_WEBRTC)
#include "transport/webrtc/data_channel_control.h"
#endif

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace remote_stream {

    static const char *kTag = "KvsTransport";

    // 下行音频(G.711 PCMU/μ-law)解码 + Catmull-Rom 三次插值重采样
    // 共用实现见 transport/webrtc/audio_decode.h（KVS/self_webrtc/p2p 三后端共享，
    // 消除原线性插值的频谱镜像失真）。

    KvsTransport::KvsTransport() = default;

    KvsTransport::~KvsTransport() { Fini(); }

    int KvsTransport::Init(const TransportConfig &cfg,
                           StreamTransportListener *listener) {
        if (inited_) return 0;
        if (!listener) {
            LOGE("[%s] listener is null", kTag);
            return -1;
        }

        listener_ = listener;
        kvs_cfg_ = *static_cast<KvsCfg *>(cfg.backend_config);
        // 起始目标码率对齐编码器实际初始码率（video_bitrate_bps，yaml 配 4M），
        // 不能直接用 start_bitrate_bps(1M)：首个 TWCC 反馈就会把编码器从 4M 压到 1M。
        const int initial_bps = cfg.video.bitrate_bps > 0
                                    ? cfg.video.bitrate_bps
                                    : kvs_cfg_.start_bitrate_bps;
        target_bitrate_bps_ =
            std::max(kvs_cfg_.min_bitrate_bps,
                     std::min(initial_bps, kvs_cfg_.max_bitrate_bps));
        initial_bitrate_bps_ = target_bitrate_bps_;
        congest_streak_ = 0;

        if (kvs_cfg_.channel_name.empty()) {
            LOGE("[%s] channel_name is empty", kTag);
            return -2;
        }

        STATUS ret = initKvsWebRtc();
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] initKvsWebRtc failed: 0x%08x", kTag, ret);
            return -3;
        }

        int sig_ret = InitSignaling(kvs_cfg_);
        if (sig_ret != 0) {
            LOGE("[%s] InitSignaling failed: %d", kTag, sig_ret);
            deinitKvsWebRtc();
            return -4;
        }

        sig_ret = ConnectSignaling();
        if (sig_ret != 0) {
            LOGE("[%s] ConnectSignaling failed: %d", kTag, sig_ret);
            freeSignalingClient(&signaling_handle_);
            deinitKvsWebRtc();
            return -5;
        }

        inited_ = true;

        // 启动 viewer 心跳看门狗：KVS SDK 不主动检测 viewer 离开，靠这里轮询收包时间戳兜底。
        watchdog_running_.store(true);
        watchdog_ = std::thread(&KvsTransport::WatchdogLoop, this);

        LOGI("[%s] Init OK, channel=%s region=%s", kTag,
             kvs_cfg_.channel_name.c_str(), kvs_cfg_.region.c_str());
        return 0;
    }

    void KvsTransport::Fini() {
        if (!inited_) return;

        // 先停看门狗并 join，确保它不在动 pc_ 时与下面的拆释放竞争
        {
            std::lock_guard<std::mutex> wlock(watchdog_mtx_);
            watchdog_running_.store(false);
        }
        watchdog_cv_.notify_all();
        if (watchdog_.joinable()) watchdog_.join();

        // pc_ 必须【摘出后解锁再 free】（同 CreatePeerConnection/Watchdog 的理由）：
        // freePeerConnection join ICE/DTLS 线程，其状态回调 HandleDisconnect 要 lock(mutex_)，
        // 持锁 free → join 持锁回调 = 死锁。单 viewer 仍连着时 Ctrl-C 走 Fini 也会触发，故这里同样修。
        PRtcPeerConnection fini_pc = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            fini_pc = pc_;
            pc_ = nullptr;
            video_transceiver_ = nullptr;
        }
        if (fini_pc) {
            closePeerConnection(fini_pc);
            freePeerConnection(&fini_pc);
        }

        // freeSignalingClient 同样不持锁：信令投递线程上的 messageReceivedFn(OFFER)→
        // CreatePeerConnection 会 lock(mutex_)，持锁 freeSignalingClient join 它 → 同类死锁。
        if (signaling_handle_ != INVALID_SIGNALING_CLIENT_HANDLE_VALUE) {
            freeSignalingClient(&signaling_handle_);
        }

        // 释放顺序：先 freeSignalingClient（detach provider），再释放凭证 provider 本身
        FreeCredentialProvider();

        deinitKvsWebRtc();

        // 收尾状态：此刻所有 SDK 线程(ICE/DTLS/信令)均已 join，无并发，短暂加锁置位即可。
        {
            std::lock_guard<std::mutex> lock(mutex_);
            connected_ = false;
            signaling_connected_ = false;
            inited_ = false;
            answer_desc_valid_ = false;
            answer_sent_ = false;
            remote_desc_set_ = false;
            pending_ice_candidates_.clear();
            pending_remote_candidates_.clear();
            listener_ = nullptr;
        }

        LOGI("[%s] Fini OK", kTag);
    }

    // static
    int64_t KvsTransport::NowMs() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }

    void KvsTransport::HandleDisconnect() {
        // 幂等：已断开则不重复处理（看门狗与 SDK 状态回调可能并发触发）
        if (!connected_.exchange(false)) {
            return;
        }
        // 仅重置 offer/answer 周期状态，下个 viewer 干净起步
        {
            std::lock_guard<std::mutex> lock(mutex_);
            answer_sent_ = false;
            answer_desc_valid_ = false;
            pending_ice_candidates_.clear();
            remote_desc_set_ = false;
            pending_remote_candidates_.clear();
        }
        // ⚠️ 绝不在此处 freePeerConnection：本函数可能由 ICE/DTLS 状态回调(CLOSED 等)在
        // ICE/DTLS 线程上调用，freePeerConnection 会 join 该线程 → 自连接死锁，mutex_ 永久
        // 占用 → 下个 offer 的 CreatePeerConnection 阻塞在 mutex_ → 重连彻底失败（实测）。
        // 改为置 teardown_pending_，由看门狗线程(自己线程，join 别的线程安全)异步 free；
        // 或由下个 offer 的 CreatePeerConnection(信令线程)释放。teardown_gen_ 标记待释放世代，
        // 期间若来新 offer（世代变）则看门狗放弃释放，由 CreatePeerConnection 自己处理旧 pc。
        teardown_gen_.store(pc_generation_.load());
        teardown_pending_.store(true);
        if (listener_) listener_->OnDisconnected();
        LOGI("[%s] viewer disconnected (connected_=false; pc free deferred, gen=%llu)",
             kTag, (unsigned long long)teardown_gen_.load());
    }

    void KvsTransport::WatchdogLoop() {
        LOGI("[%s] watchdog started (poll=%dms loss=%dms)", kTag,
             kWatchdogPollMs, kViewerLossMs);

        while (watchdog_running_.load()) {
            // 等一个轮询周期；Fini 置 running_=false + notify 可即时唤醒
            {
                std::unique_lock<std::mutex> lock(watchdog_mtx_);
                watchdog_cv_.wait_for(lock,
                                      std::chrono::milliseconds(kWatchdogPollMs),
                                      [this] { return !watchdog_running_.load(); });
            }
            if (!watchdog_running_.load()) break;

            // 异步释放 pc_：HandleDisconnect（可能在 SDK 状态回调线程触发）只置 teardown_pending_，
            // 由本看门狗线程真正 free。本线程 != ICE/DTLS 线程，freePeerConnection join 它们安全。
            // 仅当世代未变（期间没有新 offer 建新 pc）才释放；否则交给 CreatePeerConnection 处理旧 pc。
            if (teardown_pending_.exchange(false)) {
                // 摘出后【解锁】再 free，理由同 CreatePeerConnection：freePeerConnection join
                // ICE/DTLS 线程，其状态回调 HandleDisconnect 要 lock(mutex_)，持锁 free 必死锁。
                PRtcPeerConnection stale_pc = nullptr;
                uint64_t stale_gen = teardown_gen_.load();
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (pc_ && pc_generation_.load() == stale_gen) {
                        stale_pc = pc_;
                        pc_ = nullptr;
                        video_transceiver_ = nullptr;
                    }
                }
                if (stale_pc) {
                    LOGI("[%s] watchdog freeing pc_ (gen=%llu)", kTag,
                         (unsigned long long)stale_gen);
                    closePeerConnection(stale_pc);
                    freePeerConnection(&stale_pc);
                }
            }

            if (!connected_.load()) {
                // 未连接：重置观察值，下个 viewer 连入时由 CONNECTED 回调重新种值
                last_viewer_fb_ms_.store(0);
                continue;
            }

            // 存活信号：BWE/TWCC 反馈到达（peerConnectionOnSenderBandwidthEstimation 回调更新
            // last_viewer_fb_ms_）。viewer 在收流时浏览器每 ~1s 发 TWCC，关页/断网即停。
            // 不再用 rtcPeerConnectionGetMetrics(INBOUND_RTP) 的 lastPacketReceivedTimestamp：
            //   master 是 send-only，不收 RTP，inbound 那一路无数据→返回 0xe
            //   (STATUS_ICE_CANDIDATE_PAIR_LIST_EMPTY 段，Include.h:377)。注意这只代表 inbound 路无意义，
            //   candidate/outbound 路在本构建(ENABLE_STATS_CALCULATION_CONTROL=OFF)下完全可用——
            //   见 CONNECTED 回调里取 selected candidate type 判断 P2P 路径。
            int64_t now = NowMs();
            int64_t last_bwe = last_viewer_fb_ms_.load();    // 0 = TWCC 从未触发
            int64_t last_recv = last_recv_change_ms_.load(); // CONNECTED 时种值（兜底基线）
            int64_t last_alive = (last_bwe > 0 && last_bwe > last_recv) ? last_bwe : last_recv;
            int64_t idle = now - last_alive;
            bool bwe_seen = (last_bwe > 0);

            // 仅当曾观测到 BWE 心跳（证明监测生效）后才判超时，避免首轮 poll 慢/无 TWCC 时误杀。
            // browser 主动关页会走 CLOSED 路径（更早触发），这里只兜底"断网无 CLOSED"场景。
            if (bwe_seen && idle >= kViewerLossMs) {
                LOGI("[%s] watchdog: no viewer activity for %lldms, treat as gone", kTag,
                     (long long)idle);
                HandleDisconnect();
            }
        }

        LOGI("[%s] watchdog stopped", kTag);
    }

    bool KvsTransport::IsConnected() const { return connected_.load(); }

    int KvsTransport::SendVideo(const VideoPacket &pkt) {
        // 全程持锁：video_transceiver_ 由信令线程在 CreatePeerConnection 里创建、由
        // Fini 里 freePeerConnection 释放，推流线程必须持锁防止使用已释放的 transceiver。
        // writeFrame 为入队操作，持锁时间短。
        std::lock_guard<std::mutex> lock(mutex_);
        if (!connected_ || !video_transceiver_) return -1;

        Frame frame;
        frame.version = FRAME_CURRENT_VERSION;
        frame.flags = pkt.is_key_frame ? FRAME_FLAG_KEY_FRAME : FRAME_FLAG_NONE;
        frame.frameData = const_cast<PBYTE>(pkt.data);
        frame.size = static_cast<UINT32>(pkt.len);
        frame.presentationTs = static_cast<UINT64>(pkt.pts_us) * 10;
        frame.decodingTs = frame.presentationTs;
        frame.duration = 0;
        frame.trackId = DEFAULT_VIDEO_TRACK_ID;
        frame.index = frame_index_++;

        STATUS ret = writeFrame(video_transceiver_, &frame);
        if (ret != STATUS_SUCCESS && ret != STATUS_SRTP_NOT_READY_YET) {
            LOGW("[%s] writeFrame failed: 0x%08x size=%u key=%d", kTag, ret,
                 frame.size, pkt.is_key_frame);
            return -2;
        }
        return 0;
    }

    int KvsTransport::InitSignaling(const KvsCfg &kvs) {
        auto *info = new (signaling_info_storage_) SignalingClientInfo{};
        info->version = SIGNALING_CLIENT_INFO_CURRENT_VERSION;
        // clientId 是 CHAR[MAX_SIGNALING_CLIENT_ID_LEN+1] 数组（Include.h:1550），需拷贝不能赋值
        STRNCPY(info->clientId, "mower_master", MAX_SIGNALING_CLIENT_ID_LEN);
        info->loggingLevel = LOG_LEVEL_INFO;
        info->cacheFilePath = nullptr;
        info->signalingClientCreationMaxRetryAttempts = CREATE_SIGNALING_CLIENT_RETRY_ATTEMPTS_SENTINEL_VALUE;

        auto *channel = new (channel_info_storage_) ChannelInfo{};
        channel->version = CHANNEL_INFO_CURRENT_VERSION;
        channel->pChannelName = const_cast<PCHAR>(kvs.channel_name.c_str());
        channel->pRegion = const_cast<PCHAR>(kvs.region.c_str());
        channel->channelRoleType = SIGNALING_CHANNEL_ROLE_TYPE_MASTER;
        // 对照 KVS sample(Common.c:952-974)补齐 ChannelInfo 字段:缺 channelType/retry/reconnect/
        // cachingPolicy 等会导致 state machine 推不进 READY → signalingConnectSync 报 INVALID_STREAM_STATE(0x5200000e)。
        channel->channelType = SIGNALING_CHANNEL_TYPE_SINGLE_MASTER;
        channel->pKmsKeyId = nullptr;
        channel->tagCount = 0;
        channel->pTags = nullptr;
        channel->cachingPolicy = SIGNALING_API_CALL_CACHE_TYPE_FILE_EXCEPT_DESCRIBE_MEDIA;
        channel->cachingPeriod = SIGNALING_API_CALL_CACHE_TTL_SENTINEL_VALUE;
        channel->asyncIceServerConfig = TRUE;
        channel->retry = TRUE;
        channel->reconnect = TRUE;
        channel->messageTtl = 0;
        // AWS root CA(signaling/TURN 的 TLS 信任根)。env 优先。
        // ⚠ 必须是"首证 = Amazon Root CA 1"的文件:KVS 经 lws 4.3 的 client_ssl_ca_mem 加载 CA,
        // 该路径只 d2i_X509 一次,仅把文件【第一个】证书放进 trust store 并 set_cert_store 覆盖系统 CA
        // (见 memory:kvs-cacert-sparse-bundle)。用完整 bundle(/etc/ssl/certs/ca-certificates.crt,
        // 首证 ACCVRAIZ1)→ AWS 链 err=20 depth=2。
        // 默认用 buildroot ca-certificates 自带的单根 Amazon_Root_CA_1.pem(sha256 2c43952e…,rootfs 标配)。
        const char *ca_path = std::getenv("AWS_KVS_CACERT_PATH");
        channel->pCertPath = const_cast<PCHAR>(ca_path ? ca_path : "/etc/ssl/certs/Amazon_Root_CA_1.pem");

        auto *callbacks = new (signaling_callbacks_storage_) SignalingClientCallbacks{};
        callbacks->version = SIGNALING_CLIENT_CALLBACKS_CURRENT_VERSION;
        callbacks->customData = reinterpret_cast<UINT64>(this);
        callbacks->messageReceivedFn = [](UINT64 customData,
                                          PReceivedSignalingMessage pMsg)
            -> STATUS {
            auto *self = reinterpret_cast<KvsTransport *>(customData);
            if (!self || !pMsg) return STATUS_SUCCESS;

            LOGI("[%s] Signaling msg: type=%u peer=%s", kTag,
                 pMsg->signalingMessage.messageType,
                 pMsg->signalingMessage.peerClientId);

            switch (pMsg->signalingMessage.messageType) {
            case SIGNALING_MESSAGE_TYPE_OFFER: {
                std::string offer_sdp(pMsg->signalingMessage.payload,
                                      pMsg->signalingMessage.payloadLen);
                self->peer_client_id_ = pMsg->signalingMessage.peerClientId;

                if (self->CreatePeerConnection(self->kvs_cfg_) != 0) {
                    LOGE("[%s] CreatePeerConnection failed on Offer", kTag);
                    break;
                }

                if (self->HandleSdpOffer(offer_sdp) != 0) {
                    LOGE("[%s] HandleSdpOffer failed", kTag);
                    break;
                }

                if (self->SendSdpAnswer(self->peer_client_id_) != 0) {
                    LOGE("[%s] SendSdpAnswer failed", kTag);
                    break;
                }
                break;
            }
            case SIGNALING_MESSAGE_TYPE_ICE_CANDIDATE: {
                std::string candidate_sdp(pMsg->signalingMessage.payload,
                                          pMsg->signalingMessage.payloadLen);
                // 单 pc 架构：viewer 切换窗口（旧 pc 已 detach、新 pc 尚未 setRemoteDescription）
                // 期间到达的远端 candidate 直接 addIceCandidate 会丢/加到错对象 → 新 pc 缺对端候选
                // → 0x5a00000d。统一缓冲，HandleSdpOffer 里 setRemoteDescription 成功后 flush。
                std::lock_guard<std::mutex> lock(self->mutex_);
                if (self->pc_ && self->remote_desc_set_) {
                    addIceCandidate(self->pc_,
                                    const_cast<PCHAR>(candidate_sdp.c_str()));
                } else {
                    self->pending_remote_candidates_.push_back(candidate_sdp);
                }
                break;
            }
            default:
                LOGW("[%s] Unknown signaling msg type: %u", kTag,
                     pMsg->signalingMessage.messageType);
                break;
            }
            return STATUS_SUCCESS;
        };

        callbacks->errorReportFn =
            [](UINT64 customData, STATUS status, PCHAR msg, UINT32 msgLen) -> STATUS {
            LOGE("[%s] Signaling error: 0x%08x msg=%.*s", kTag, status, msgLen, msg);
            return STATUS_SUCCESS;
        };

        callbacks->stateChangeFn =
            [](UINT64 customData, SIGNALING_CLIENT_STATE state) -> STATUS {
            LOGI("[%s] Signaling state: %u", kTag, state);
            return STATUS_SUCCESS;
        };

        return 0;
    }

    int KvsTransport::ConnectSignaling() {
        // 凭证 provider 由成员持有，Fini 时在 freeSignalingClient 之后释放
        auto *dbg = reinterpret_cast<PChannelInfo>(channel_info_storage_);
        LOGI("[%s] ConnectSignaling dbg region=[%s] pRegion=[%s] pChannelName=[%s]",
             kTag, kvs_cfg_.region.c_str(),
             dbg->pRegion ? dbg->pRegion : "(null)",
             dbg->pChannelName ? dbg->pChannelName : "(null)");
        cred_provider_ = nullptr;
        cred_provider_is_iot_ = false;

        if (!kvs_cfg_.access_key.empty() && !kvs_cfg_.secret_key.empty()) {
            // createStaticCredentialProvider 实际 8 参（common/Include.h:621）：
            // (accessKey, accessKeyLen, secretKey, secretKeyLen,
            //  sessionToken, sessionTokenLen, expiration, &provider)
            PCHAR session_token =
                kvs_cfg_.session_token.empty()
                    ? nullptr
                    : const_cast<PCHAR>(kvs_cfg_.session_token.c_str());
            STATUS ret = createStaticCredentialProvider(
                const_cast<PCHAR>(kvs_cfg_.access_key.c_str()), 0,
                const_cast<PCHAR>(kvs_cfg_.secret_key.c_str()), 0,
                session_token, 0,
                // SDK 期望 100ns 绝对时间（common/Include.h），配置层存 Unix 秒 → 此处换算。
                // expiration=0 会被 KVS 判为"立即过期"(GetToken state: now >= expiration → NOT_AUTHORIZED
                // → state machine INVALID_STREAM_STATE 0x5200000e)。静态 AKSK 永不过期,未配时用 UINT64_MAX。
                kvs_cfg_.credential_expiration
                    ? kvs_cfg_.credential_expiration * HUNDREDS_OF_NANOS_IN_A_SECOND
                    : (UINT64)-1,
                &cred_provider_);
            if (ret != STATUS_SUCCESS) {
                LOGE("[%s] createStaticCredentialProvider failed: 0x%08x", kTag, ret);
                return -1;
            }
            // dbg: 直接调 getCredentialsFn 看 KVS 拿到的凭证(确认 accessKeyLen/expiration,排查 GetToken NOT_AUTHORIZED)
            {
                PAwsCredentials dbg_creds = nullptr;
                cred_provider_->getCredentialsFn(cred_provider_, &dbg_creds);
                if (dbg_creds) {
                    LOGI("[%s] dbg creds akLen=%u skLen=%u expiration=%llu GETTIME=%llu expired=%d",
                         kTag, dbg_creds->accessKeyIdLen, dbg_creds->secretKeyLen,
                         (unsigned long long)dbg_creds->expiration,
                         (unsigned long long)GETTIME(),
                         (int)(GETTIME() >= dbg_creds->expiration));
                } else {
                    LOGE("[%s] dbg creds returned NULL!", kTag);
                }
            }
        } else if (!kvs_cfg_.iot_endpoint.empty() && !kvs_cfg_.iot_cert_path.empty() && !kvs_cfg_.iot_private_key_path.empty()) {
            // IoT Core 证书凭证：x509 设备证书 + 私钥 → <endpoint>/role-aliases/<alias>/credentials 换 STS。
            // 参数序（common/Include.h）：endpoint, cert, key, ca(可空), role_alias, thing_name, &provider。
            if (kvs_cfg_.iot_role_alias.empty()) {
                LOGE("[%s] IoT 模式缺少 kvs_iot_role_alias", kTag);
                return -1;
            }
            // thingName 用 channel_name（AWS sample Common.c 中 CNAME 与 thingName 同值）。
            const char *ca_path = kvs_cfg_.iot_ca_cert_path.empty()
                                      ? nullptr
                                      : kvs_cfg_.iot_ca_cert_path.c_str();
            LOGI("[%s] 使用 IoT 证书凭证: endpoint=%s role_alias=%s thing=%s",
                 kTag, kvs_cfg_.iot_endpoint.c_str(),
                 kvs_cfg_.iot_role_alias.c_str(), kvs_cfg_.channel_name.c_str());
            STATUS ret = createLwsIotCredentialProvider(
                const_cast<PCHAR>(kvs_cfg_.iot_endpoint.c_str()),
                const_cast<PCHAR>(kvs_cfg_.iot_cert_path.c_str()),
                const_cast<PCHAR>(kvs_cfg_.iot_private_key_path.c_str()),
                const_cast<PCHAR>(ca_path),
                const_cast<PCHAR>(kvs_cfg_.iot_role_alias.c_str()),
                const_cast<PCHAR>(kvs_cfg_.channel_name.c_str()),
                &cred_provider_);
            if (ret != STATUS_SUCCESS) {
                LOGE("[%s] createLwsIotCredentialProvider failed: 0x%08x", kTag, ret);
                return -1;
            }
            cred_provider_is_iot_ = true;
            // 首次 getCredentialsFn 触发证书 → STS 交换；失败会在后续
            // createSignalingClientSync / signalingClientFetchSync 暴露（GET_TOKEN 失败）。
        } else {
            LOGE("[%s] No credential configured (need AKSK or IoT)", kTag);
            return -2;
        }

        STATUS ret = createSignalingClientSync(
            reinterpret_cast<PSignalingClientInfo>(signaling_info_storage_),
            reinterpret_cast<PChannelInfo>(channel_info_storage_),
            reinterpret_cast<PSignalingClientCallbacks>(signaling_callbacks_storage_),
            cred_provider_, &signaling_handle_);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] createSignalingClientSync failed: 0x%08x", kTag, ret);
            FreeCredentialProvider();
            return -3;
        }

        // 推进 state machine 到 READY(describeChannel/getEndpoint/getIceConfig)。
        // createSignalingClientSync 只到 GET_TOKEN,漏掉这步会卡住 → signalingClientConnectSync
        // 报 INVALID_STREAM_STATE(0x5200000e)。参考 KVS sample Common.c:1082。
        ret = signalingClientFetchSync(signaling_handle_);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] signalingClientFetchSync failed: 0x%08x", kTag, ret);
            freeSignalingClient(&signaling_handle_);
            FreeCredentialProvider();
            return -5;
        }

        ret = signalingClientConnectSync(signaling_handle_);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] signalingClientConnectSync failed: 0x%08x", kTag, ret);
            freeSignalingClient(&signaling_handle_);
            FreeCredentialProvider();
            return -4;
        }

        signaling_connected_ = true;
        LOGI("[%s] Signaling connected, channel=%s", kTag,
             kvs_cfg_.channel_name.c_str());
        return 0;
    }

    void KvsTransport::FreeCredentialProvider() {
        if (!cred_provider_) return;
        // 静态 AKSK 与 IoT 证书两种 provider 的释放 API 不同，按创建来源配对调用
        if (cred_provider_is_iot_) {
            freeIotCredentialProvider(&cred_provider_);
        } else {
            freeStaticCredentialProvider(&cred_provider_);
        }
        cred_provider_ = nullptr;
        cred_provider_is_iot_ = false;
    }

    int KvsTransport::CreatePeerConnection(const KvsCfg &kvs) {
        // 旧 pc（上个 viewer）必须【摘出后解锁再 free】。freePeerConnection 会 join ICE/DTLS 线程，
        // 而这些线程上的连接状态回调会调 HandleDisconnect→lock(mutex_)。若持着 mutex_ 去 free，
        // 则 join 等 ICE 线程退出、ICE 线程等 mutex_ → 经典 AB-BA 死锁。第二个 viewer 的 offer 到来
        // 时正要拆掉还在 READY 流媒体的旧 pc，其 READY→FAILED 回调(0x5a000025)立刻触发该死锁，
        // 信令线程永久持有 mutex_ → 后续 Fini 的 lock(mutex_) 永远拿不到 → Ctrl-C 退不出（实测）。
        // 注意：free 期间旧 pc 的 FAILED/CLOSED 回调会落在本对象上，锁外 free 让它能正常拿到锁跑完
        // HandleDisconnect（幂等 + 世代保护），不会误伤下面即将创建的新 pc。
        PRtcPeerConnection old_pc = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            old_pc = pc_;
            pc_ = nullptr; // 立即对并发的推流线程/SendVideo 可见：旧 transceiver 已失效
            video_transceiver_ = nullptr;
            // 新的 offer/answer 周期：重置 candidate 缓冲状态，answer 发出前所有 candidate 排队。
            answer_sent_ = false;
            answer_desc_valid_ = false;
            pending_ice_candidates_.clear();
            remote_desc_set_ = false;
            pending_remote_candidates_.clear();
        }
        if (old_pc) {
            closePeerConnection(old_pc);
            freePeerConnection(&old_pc); // old_pc 为局部副本，free 内部将其置空
        }

        std::lock_guard<std::mutex> lock(mutex_);

        RtcConfiguration rtc_config = {};
        rtc_config.iceTransportPolicy = ICE_TRANSPORT_POLICY_ALL;
        // TURN READY 需要 6-11 秒（ALLOCATE+PERMISSION+BIND_CHANNEL），
        // 默认 nomination timeout 12 秒太紧 → nomination 在 TURN READY 前发 STUN → 0x5a000027 PEER_NOT_USABLE。
        // 给 30 秒让 TURN 有足够时间 READY。
        rtc_config.kvsRtcConfiguration.iceCandidateNominationTimeout = 30 * HUNDREDS_OF_NANOS_IN_A_SECOND;
        // 必须显式加 STUN server（srflx candidate gather），IceConfigInfo.uris 只含 TURN。
        // 没srflx → 外网viewer的ICE pair不足 → 连不上（对照 sample Common.c:408）。
        // 域名后缀按 AWS 分区走：cn-* 是 aws-cn 分区，主机名是 .amazonaws.com.cn；其余标准分区
        // 是 .amazonaws.com。固定用 .amazonaws.com 会让 cn-north-1 拼出不存在的主机名 →
        // getaddrinfo 0x5800001b → 无 srflx → gathering 顶到 10s 超时、跨网 viewer 偏慢/连不上。
        // SDK 自带 KINESIS_VIDEO_STUN_URL_POSTFIX_CN 与 AWS_CN_REGION_PREFIX("cn-") 约定。
        const char *stun_postfix =
            kvs.region.find("cn-") == 0 ? KINESIS_VIDEO_STUN_URL_POSTFIX_CN
                                        : KINESIS_VIDEO_STUN_URL_POSTFIX;
        SNPRINTF(rtc_config.iceServers[0].urls, MAX_ICE_CONFIG_URI_LEN,
                 KINESIS_VIDEO_STUN_URL, kvs.region.c_str(), stun_postfix);
        // 从信令服务获取 ICE 配置（含 AWS 托管 STUN/TURN，TURN 自带 userName/password）。
        // ⚠️ 不能硬编码 KINESIS_VIDEO_STUN_URL——它是 "stun:stun.kinesisvideo.%s.%s:443"
        //    格式串（Include.h:905），直接拷贝会得到字面 "%s"，ICE 无法工作。
        //    标准做法：signalingClientGetIceConfigInfoCount/Info（Include.h:2385/2400）。
        if (signaling_handle_ != INVALID_SIGNALING_CLIENT_HANDLE_VALUE) {
            UINT32 ice_count = 0;
            if (signalingClientGetIceConfigInfoCount(signaling_handle_, &ice_count) ==
                    STATUS_SUCCESS &&
                ice_count > 0) {
                UINT32 placed = 1; // 0 = STUN，TURN 从 1 开始
                // 只用第一个 IceConfigInfo（对照 sample Common.c maxTurnServer=1）。
                // 用多个 TURN server 会导致 ALLOCATE+BIND_CHANNEL 总耗时 8s+，
                // nomination 在 TURN READY 前发 STUN → 0x5a000027 PEER_NOT_USABLE。
                for (UINT32 i = 0; i < ice_count && i < 1 && placed < MAX_ICE_SERVERS_COUNT; ++i) {
                    PIceConfigInfo ice = nullptr;
                    if (signalingClientGetIceConfigInfo(signaling_handle_, i, &ice) !=
                            STATUS_SUCCESS ||
                        !ice) {
                        continue;
                    }
                    for (UINT32 j = 0; j < ice->uriCount && placed < MAX_ICE_SERVERS_COUNT;
                         ++j, ++placed) {
                        STRNCPY(rtc_config.iceServers[placed].urls, ice->uris[j],
                                MAX_ICE_CONFIG_URI_LEN);
                        STRNCPY(rtc_config.iceServers[placed].username, ice->userName,
                                MAX_ICE_CONFIG_USER_NAME_BUFFER_LEN);
                        // RtcIceServer 字段名为 credential，对应 IceConfigInfo 的 password
                        STRNCPY(rtc_config.iceServers[placed].credential, ice->password,
                                MAX_ICE_CONFIG_CREDENTIAL_BUFFER_LEN);
                    }
                }
                LOGI("[%s] ICE servers from signaling: %u", kTag, placed);
            } else {
                LOGW("[%s] No ICE config from signaling, ICE may fail", kTag);
            }
        }

        STATUS ret = createPeerConnection(&rtc_config, &pc_);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] createPeerConnection failed: 0x%08x", kTag, ret);
            return -1;
        }

        // addSupportedCodec 实际签名 (PRtcPeerConnection, RTC_CODEC)（Include.h:2223），
        // 必须在 createPeerConnection 之后、addTransceiver 之前调用。
        addSupportedCodec(
            pc_, RTC_CODEC_H264_PROFILE_42E01F_LEVEL_ASYMMETRY_ALLOWED_PACKETIZATION_MODE);
        addSupportedCodec(pc_, RTC_CODEC_MULAW); // 下行音频走 PCMU/μ-law（设备库无 opus_decode）

        // 必须先加 audio transceiver（匹配 viewer offer 的 m=audio mid:0）。
        // 如果只加 video，KVS SDK 会把 video 分配到 mid:0，但 viewer answer 里 audio(mid:0)
        // 被 reject(port=0) → 浏览器忽略所有 sdpMid:"0" 的 candidate → viewer 不知道 master 地址
        // → nomination STUN 无响应 → ICE FAILED。对照 sample Common.c 同时创建 audio+video。
        //
        // audio 现为 RECVONLY 真收下行语音（viewer 麦克风→设备喇叭，PCMU/μ-law）；仍必须先于
        // video 加以保 audio=mid:0。收帧经 transceiverOnFrame→HandleDownstreamPcmu 解码重采样
        // → OnDownstreamAudio→声卡（链路照搬 webrtc_session，详见 docs/0714/kvs_下行语音方案.md）。
        RtcMediaStreamTrack audio_track = {};
        audio_track.codec = RTC_CODEC_MULAW;
        audio_track.kind = MEDIA_STREAM_TRACK_KIND_AUDIO;
        STRNCPY(audio_track.trackId, "audio_track", MAX_MEDIA_STREAM_ID_LEN);
        // streamId 必须非空，否则 SDK 生成 "a=msid: audio_track"（冒号后空格、stream-id 空）
        // → Chrome setRemoteDescription 报 "Missing stream ID in msid attribute" 拒收。
        // 用 SDK 默认 stream 名 myKvsVideoStream（与 a=msid-semantic: WMS myKvsVideoStream 对齐）。
        STRNCPY(audio_track.streamId, "myKvsVideoStream", MAX_MEDIA_STREAM_ID_LEN);
        RtcRtpTransceiverInit audio_init = {};
        audio_init.direction = RTC_RTP_TRANSCEIVER_DIRECTION_RECVONLY;
        PRtcRtpTransceiver audio_transceiver = nullptr;
        if (addTransceiver(pc_, &audio_track, &audio_init, &audio_transceiver) ==
            STATUS_SUCCESS) {
            audio_transceiver_ = audio_transceiver;
            // 注册收帧回调（API：transceiverOnFrame，Include.h:2146；RtcOnFrame=VOID(*)(UINT64,PFrame)）。
            // 仅挂在 audio_transceiver_ 上 → 回调只来音频；video_transceiver_ 是 SENDONLY 不收帧，
            // 无需过滤。回调在 KVS SDK 收线程触发，HandleDownstreamPcmu 只做查表/重采样/入队，非阻塞。
            transceiverOnFrame(
                audio_transceiver_, reinterpret_cast<UINT64>(this),
                [](UINT64 customData, PFrame pf) -> VOID {
                    auto *self = reinterpret_cast<KvsTransport *>(customData);
                    if (!self || !pf || !pf->frameData || pf->size == 0) return;
                    self->HandleDownstreamPcmu(pf->frameData, pf->size);
                });
            LOGI("[%s] audio transceiver RECVONLY (PCMU/μ-law) + onFrame 已注册", kTag);
        } else {
            LOGW("[%s] audio addTransceiver 失败，下行语音不可用（视频不受影响）", kTag);
        }

        RtcMediaStreamTrack video_track = {};
        video_track.codec =
            RTC_CODEC_H264_PROFILE_42E01F_LEVEL_ASYMMETRY_ALLOWED_PACKETIZATION_MODE;
        video_track.kind = MEDIA_STREAM_TRACK_KIND_VIDEO;
        STRNCPY(video_track.trackId, "video_track", MAX_MEDIA_STREAM_ID_LEN);
        STRNCPY(video_track.streamId, "myKvsVideoStream", MAX_MEDIA_STREAM_ID_LEN);

        RtcRtpTransceiverInit transceiver_init = {};
        transceiver_init.direction = RTC_RTP_TRANSCEIVER_DIRECTION_SENDONLY;

        ret = addTransceiver(pc_, &video_track, &transceiver_init,
                             &video_transceiver_);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] addTransceiver failed: 0x%08x", kTag, ret);
            freePeerConnection(&pc_);
            return -2;
        }

        peerConnectionOnIceCandidate(
            pc_, reinterpret_cast<UINT64>(this),
            [](UINT64 customData, PCHAR candidate_sdp) -> VOID {
                auto *self = reinterpret_cast<KvsTransport *>(customData);
                if (!self) return;

                if (!candidate_sdp) {
                    LOGI("[%s] ICE candidate gathering complete", kTag);
                    return;
                }

                if (self->signaling_handle_ ==
                    INVALID_SIGNALING_CLIENT_HANDLE_VALUE) {
                    LOGW("[%s] Signaling not ready, skip ICE candidate send", kTag);
                    return;
                }

                self->SendIceCandidate(candidate_sdp);
            });

        peerConnectionOnConnectionStateChange(
            pc_, reinterpret_cast<UINT64>(this),
            [](UINT64 customData,
               RTC_PEER_CONNECTION_STATE new_state) -> VOID {
                auto *self = reinterpret_cast<KvsTransport *>(customData);
                if (!self) return;

                LOGI("[%s] Connection state: %u", kTag, new_state);

                switch (new_state) {
                case RTC_PEER_CONNECTION_STATE_CONNECTED:
                    self->connected_ = true;
                    // 新 viewer 会话：重置码率控制器与编码器目标码率，避免继承上个 viewer
                    // 被 BWE 压低后的值（恢复 1s×1.1 从 800k 爬回 4M 需 ~15s，新会话开局就糊）。
                    self->target_bitrate_bps_ = self->initial_bitrate_bps_;
                    self->congest_streak_ = 0;
                    self->last_bitrate_adjust_ms_ = 0;
                    if (self->listener_)
                        self->listener_->OnTargetBitrateChanged(self->initial_bitrate_bps_);
                    // 为看门狗种兜底基线（last_recv_change_ms_）；BWE 心跳到达后会覆盖之
                    self->last_recv_change_ms_.store(KvsTransport::NowMs());
                    // 打印【选中的 ICE candidate 路径】用于判断是否局域网 P2P 直连：
                    //   host  = 本地直连（局域网 P2P）
                    //   srflx = STUN 反射（公网 P2P，经 NAT 穿透，仍是端到端）
                    //   relay = TURN 中继（非 P2P，媒体经中转服务器转发）
                    // 实现：rtcPeerConnectionGetMetrics 取 selected local/remote candidate 的 candidateType。
                    //   本构建 ENABLE_STATS_CALCULATION_CONTROL=OFF，Metrics.c 里 enableIceStats 检查未编译，
                    //   candidate stats 无条件可用（见 getIceCandidateStats 的 #ifdef 块）。
                    // 线程安全：本回调在 ICE/DTLS 线程、此刻 pc_ 有效；metrics API 只加 SDK 内部锁，
                    // 故不持 transport mutex_，以免与回调路径形成锁顺序死锁。
                    {
                        RtcStats lst = {};
                        lst.requestedTypeOfStats = RTC_STATS_TYPE_LOCAL_CANDIDATE;
                        if (rtcPeerConnectionGetMetrics(self->pc_, nullptr, &lst) == STATUS_SUCCESS) {
                            const auto &lc = lst.rtcStatsObject.localIceCandidateStats;
                            LOGI("[%s] ICE selected local: %s/%s type=%s "
                                 "(host=局域网P2P srflx=公网P2P relay=TURN中继)",
                                 kTag, lc.address, lc.protocol, lc.candidateType);
                        }
                        RtcStats rst = {};
                        rst.requestedTypeOfStats = RTC_STATS_TYPE_REMOTE_CANDIDATE;
                        if (rtcPeerConnectionGetMetrics(self->pc_, nullptr, &rst) == STATUS_SUCCESS) {
                            const auto &rc = rst.rtcStatsObject.remoteIceCandidateStats;
                            LOGI("[%s] ICE selected remote: %s/%s type=%s", kTag,
                                 rc.address, rc.protocol, rc.candidateType);
                        }
                    }
                    if (self->listener_) self->listener_->OnConnected();
                    break;
                case RTC_PEER_CONNECTION_STATE_DISCONNECTED:
                case RTC_PEER_CONNECTION_STATE_FAILED:
                case RTC_PEER_CONNECTION_STATE_CLOSED:
                    // 统一走 HandleDisconnect：销毁 pc、幂等、世代保护
                    self->HandleDisconnect();
                    break;
                default:
                    break;
                }
            });

        if (kvs.enable_twcc && video_transceiver_) {
            // 注意区分两类 BWE 回调：
            //   transceiverOnBandwidthEstimation → RtcOnBandwidthEstimation(UINT64, DOUBLE)
            //   peerConnectionOnSenderBandwidthEstimation → RtcOnSenderBandwidthEstimation
            //     (UINT64, txBytes, rxBytes, txPacketsCnt, rxPacketsCnt, duration)（Include.h:1199/1918）
            // 此处只取两类信息：① 回调到达 = TWCC 反馈到达 = viewer 在收流 → 看门狗心跳；
            //   ② 累积 txBytes 的墙钟差分 → tx 码率。其余字段(rxBytes/txPacketsCnt/rxPacketsCnt/
            //   duration)刻意忽略：SDK 从 TWCC 反馈重建的 per-report 计数/窗口不可信(实测 duration
            //   会报 1332045ms 这种远超连接时长的玄幻值，txPkts 非单调、与实际发包量也对不上)。
            //   形参用 /*name*/ 留名作文档 + 抑制 unused 告警。
            peerConnectionOnSenderBandwidthEstimation(
                pc_, reinterpret_cast<UINT64>(this),
                [](UINT64 customData, UINT32 txBytes, UINT32 /*rxBytes*/,
                   UINT32 /*txPacketsCnt*/, UINT32 /*rxPacketsCnt*/,
                   UINT64 /*duration*/) -> VOID {
                    auto *self = reinterpret_cast<KvsTransport *>(customData);
                    // TWCC 反馈到达 = viewer 还在收流。作为看门狗的心跳（比 lastPacketReceivedTimestamp
                    // 更可靠：master 是 send-only，该时间戳可能不为 RTCP 推进）。
                    if (self) {
                        self->last_viewer_fb_ms_.store(KvsTransport::NowMs());
                        // 性能测量:每 ~2s 用累积 txBytes 差分 + 墙钟差算 tx 码率
                        // (墙钟差最可靠;txBytes 为 per-pc 累积,viewer 重连 new pc 归零时用 txBytes 兜底)
                        int64_t now_ms = KvsTransport::NowMs();
                        if (self->last_bwe_log_ms_ != 0 && now_ms - self->last_bwe_log_ms_ >= 2000) {
                            int64_t dt_ms = now_ms - self->last_bwe_log_ms_;
                            UINT64 d_bytes = (txBytes >= self->prev_bwe_tx_bytes_)
                                                 ? (txBytes - self->prev_bwe_tx_bytes_)
                                                 : txBytes;
                            // bits/ms == kbit/s: d_bytes*8/dt_ms 直接得 kbps
                            UINT32 kbps = dt_ms > 0 ? (UINT32)(d_bytes * 8 / (UINT64)dt_ms) : 0;
                            LOGI("[%s] tx_stats: %u kbps (txBytes +%llu / %lld ms)", kTag,
                                 kbps, (unsigned long long)d_bytes, (long long)dt_ms);
                            self->prev_bwe_tx_bytes_ = txBytes;
                            self->last_bwe_log_ms_ = now_ms;
                        } else if (self->last_bwe_log_ms_ == 0) {
                            // 首次只种基线(无差分可报)
                            self->prev_bwe_tx_bytes_ = txBytes;
                            self->last_bwe_log_ms_ = now_ms;
                        }
                    }
                });

            transceiverOnPictureLoss(
                video_transceiver_, reinterpret_cast<UINT64>(this),
                [](UINT64 customData) -> VOID {
                    auto *self = reinterpret_cast<KvsTransport *>(customData);
                    if (!self) return;
                    LOGI("[%s] PLI received, requesting key frame", kTag);
                    if (self->listener_) self->listener_->OnRequestKeyFrame();
                });

            // 拥塞反馈注册在 PeerConnection 上（Include.h:1943），transceiver 无此 API。
            // ⚠️ 不要用 (txPackets-rxPackets)/txPackets 的瞬时窗口当丢包率：TWCC 窗口里
            // 在途/迟到包还没回执就被算成丢包，实测健康链路（lastmile 8~36ms）报出
            // 33.3%/50%/66.7%/75% 的假丢包，把码率一路 ×0.7 打到 min 100kbps 地板
            // （单帧 22~600B，画面必然糊）。改为：
            //   1) 窗口样本足够（txPackets≥20）才算丢包率，且在途包不算丢；
            //   2) delayTrend 或丢包告警需连续 4 次（≈2s）确认才降码率；
            //   3) 降幅放缓 ×0.85，恢复每 1s ×1.1；下限用 kvs_min_bitrate_bps（yaml 调高）。
            setOnPeerCongestionFeedbackFn(
                pc_, reinterpret_cast<UINT64>(this),
                [](UINT64 customData, PCongestionCtx ctx) -> STATUS {
                    auto *self = reinterpret_cast<KvsTransport *>(customData);
                    if (!self || !ctx) return STATUS_SUCCESS;

                    auto now_ms =
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch())
                            .count();
                    if (now_ms - self->last_bitrate_adjust_ms_ < 500)
                        return STATUS_SUCCESS;

                    const UINT64 tx_pkts = ctx->txPackets;
                    const UINT64 rx_pkts =
                        ctx->rxPackets > tx_pkts ? tx_pkts : ctx->rxPackets;
                    const double loss_pct =
                        tx_pkts >= 20 ? ((tx_pkts - rx_pkts) * 100.0 / tx_pkts)
                                      : 0.0;
                    const bool delay_congested = ctx->congestionState.delayTrend > 0.5;
                    const bool loss_congested = loss_pct > 15.0;

                    int new_bps = self->target_bitrate_bps_;
                    if (delay_congested || loss_congested) {
                        if (++self->congest_streak_ >= 4) {
                            new_bps = std::max(self->target_bitrate_bps_ * 85 / 100,
                                               self->kvs_cfg_.min_bitrate_bps);
                            self->congest_streak_ = 0;
                        }
                    } else {
                        self->congest_streak_ = 0;
                        if (loss_pct < 2.0 &&
                            ctx->congestionState.delayTrend < 0.5 &&
                            now_ms - self->last_bitrate_adjust_ms_ >= 1000) {
                            new_bps = std::min(self->target_bitrate_bps_ * 11 / 10,
                                               self->kvs_cfg_.max_bitrate_bps);
                        }
                    }

                    if (new_bps != self->target_bitrate_bps_) {
                        self->target_bitrate_bps_ = new_bps;
                        self->last_bitrate_adjust_ms_ =
                            static_cast<uint64_t>(now_ms);
                        if (self->listener_)
                            self->listener_->OnTargetBitrateChanged(new_bps);
                        LOGI("[%s] Bitrate adjusted: %d bps (loss=%.1f%% trend=%.2f)",
                             kTag, new_bps, loss_pct,
                             ctx->congestionState.delayTrend);
                    }
                    return STATUS_SUCCESS;
                });
        }

        // DataChannel（遥控信令通道）：viewer 侧 createDataChannel('control') 后 offer 带
        // m=application；rk3576/mr527 预编译库已编 DataChannel 支持（nm 证实 createDataChannel/
        // peerConnectionOnDataChannel/dataChannelOnMessage 全套符号），createAnswer 会 mirror 出
        // 正常 m=application 段 → PatchApplicationMediaSection 检测到 answer 已带 m=application 即
        // 不补 port=0（不拒绝）→ DataChannel 建立 → 本回调触发。把 UTF-8 文本透传给上层
        // OnControlMessage（与 Agora RTM OnRtmData 路径完全一致，语义解析由
        // PipelineTransportListener/EventBus 完成）。
        // ⚠️ 若某平台库未编 DataChannel：createAnswer 不生成 m=application，PatchApplicationMediaSection
        //    会补 port=0 拒绝，本回调不触发，遥控不通但视频不受影响（= 旧行为，零回退）。
        peerConnectionOnDataChannel(
            pc_, reinterpret_cast<UINT64>(this),
            [](UINT64 customData, PRtcDataChannel pRtcDataChannel) -> VOID {
                auto *self = reinterpret_cast<KvsTransport *>(customData);
                if (!self || !pRtcDataChannel) return;
                LOGI("[%s] DataChannel opened by viewer", kTag);
                dataChannelOnMessage(
                    pRtcDataChannel, customData,
                    [](UINT64 cd, PRtcDataChannel, BOOL isBinary, PBYTE pMsg,
                       UINT32 len) -> VOID {
                        auto *s = reinterpret_cast<KvsTransport *>(cd);
                        if (!s || !s->listener_ || !pMsg || len == 0) return;
                        // 红线：仅透传 UTF-8 文本（与 Agora RTM 一致），不含业务语义。
                        // binary 帧忽略——遥控协议是文本 JSON（vel/home/exit 等）。
                        if (isBinary) {
                            LOGW("[%s] DataChannel binary msg ignored (%u bytes)", kTag, len);
                            return;
                        }
                        s->listener_->OnControlMessage(
                            std::string(reinterpret_cast<const char *>(pMsg), len));
                    });
            });

        // 新 pc 建好：世代递增，使此前已发起的过期 HandleDisconnect（看门狗在 disconnect
        // 决策后、取锁前恰逢新 offer 到来）因世代不匹配而放弃，不误杀这个新 pc。
        pc_generation_.fetch_add(1);

        LOGI("[%s] PeerConnection created (gen=%llu)", kTag,
             (unsigned long long)pc_generation_.load());
        return 0;
    }

    // transceiverOnFrame 收帧回调的目标：μ-law→S16 + 8k→48k Catmull-Rom 三次插值 → OnDownstreamAudio。
    // 共用实现见 transport/webrtc/audio_decode.h（KVS 与 self_webrtc/p2p 三后端共享）。
    // 在 KVS SDK 收线程触发,下游 EnqueuePcm 为非阻塞入队，满足回调非阻塞契约。
    void KvsTransport::HandleDownstreamPcmu(const uint8_t *u, uint32_t size) {
        if (!listener_) return;
        // PFrame.frameData 经 KVS SDK JitterBuffer depay，已是纯 μ-law payload（2026-07-16 设备实测确认）。
        const size_t n_in = size; // μ-law 字节数 = 8k 样本数
        pcm48_buf_.assign(n_in * kAudioUpRatio, 0);
        DecodePcmu(u, n_in, pcm48_buf_.data(), &last_in_sample_);

        AudioFrame frame;
        frame.pcm = pcm48_buf_.data();
        frame.sample_count = pcm48_buf_.size();
        frame.sample_rate = 48000;
        frame.channels = 1;
        listener_->OnDownstreamAudio(frame); // → stream_pipeline EnqueuePcm（非阻塞）→ 声卡
    }

    // SDK 未编 DataChannel 支持（libkvsWebrtcClient.a 不含 createDataChannel，链接会报
    // undefined reference)。当 offer 含 m=application(DataChannel) 时，createAnswer 产出的
    // answer 缺 m=application 段，但 a=group:BUNDLE 仍照抄 offer 的 "0 1 2" → answer 引用了
    // 不存在的 mid:2 → 违反 RFC 8843 → 浏览器 setRemoteDescription 拒收 → remoteDescription
    // 永久为 null → 后续 addIceCandidate 抛 InvalidStateError: remote description was null。
    // 此时需补一条被拒(port 0)的 m=application 段，并从 BUNDLE 去掉 2，让 m= 数量与 offer 对齐。
    //
    // ⚠️ 但只有"offer 含 m=application"才补！否则（纯收流 viewer 不建 DataChannel，offer 只
    // audio/video 两条 m=、BUNDLE "0 1"）若仍补 m=application，answer 会凭空多出一条 m=，
    // 与 offer 的 m= 数量/顺序不符 → Chrome 报 "order of m-lines in answer doesn't match offer"
    // 拒收（跨网纯 Chrome viewer 实测）。offer_sdp 须传入以判断。
    // Chrome/Firefox 的 offer 固定 audio=0 / video=1 / application=2，故 mid:2 硬编码。
    static void PatchApplicationMediaSection(std::string &sdp, const char *offer_sdp) {
        // offer 没有 DataChannel → 无需(也不能)补，原样返回
        if (!offer_sdp || !std::strstr(offer_sdp, "m=application")) return;
        if (sdp.find("m=application") != std::string::npos) return; // answer 已带，无需补
        const char *kBUNDLE_FULL = "a=group:BUNDLE 0 1 2";
        const char *kBUNDLE_TRIM = "a=group:BUNDLE 0 1";
        size_t pos = sdp.find(kBUNDLE_FULL);
        if (pos != std::string::npos) {
            sdp.replace(pos, std::strlen(kBUNDLE_FULL), kBUNDLE_TRIM);
        }
        sdp += "m=application 0 UDP/DTLS/SCTP webrtc-datachannel\r\n";
        sdp += "c=IN IP4 0.0.0.0\r\n";
        sdp += "a=mid:2\r\n";
    }

    int KvsTransport::HandleSdpOffer(const std::string &sdp_offer) {
        if (!pc_) return -1;

        // KVS signaling 的 offer payload 是 JSON {"type":"offer","sdp":"<SDP>"},
        // 必须用 deserializeSessionDescriptionInit 提取裸 SDP(对照 sample Common.c:218)。
        // 直接 STRNCPY JSON 当 SDP 会让 setRemoteDescription 报 MISSING_ICE_VALUES(0x55000008)。
        RtcSessionDescriptionInit offer_sdp = {};
        STATUS ret = deserializeSessionDescriptionInit(
            const_cast<PCHAR>(sdp_offer.c_str()),
            (UINT32)sdp_offer.size(), &offer_sdp);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] deserializeSessionDescriptionInit failed: 0x%08x", kTag, ret);
            return -2;
        }

        ret = setRemoteDescription(pc_, &offer_sdp);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] setRemoteDescription failed: 0x%08x", kTag, ret);
            return -3;
        }

        // remote description 已就位：置 remote_desc_set_=true 并 flush 切换窗口里缓冲的远端
        // candidate（见 messageReceivedFn 的 ICE_CANDIDATE 分支）。addIceCandidate(远端) 只入 ICE
        // 候选表、不触发本端 gathering 回调，故持锁安全（与 ICE_CANDIDATE 分支串行，无回调反抢）。
        {
            std::lock_guard<std::mutex> lock(mutex_);
            remote_desc_set_ = true;
            for (const auto &c : pending_remote_candidates_) {
                addIceCandidate(pc_, const_cast<PCHAR>(c.c_str()));
            }
            pending_remote_candidates_.clear();
        }

        // createAnswer 产出的 RtcSessionDescriptionInit 必须整段保留——它填好了
        // version / useTrickleIce / type / sdp。若只取 sdp 字符串、在 SendSdpAnswer 里
        // new 一个 {} 再手填 type+sdp，会丢 version/useTrickleIce → serializeSessionDescriptionInit
        // 间歇性 STATUS_INVALID_ARG(0x5) → answer 发不出 → web viewer 永远等不到 answer
        // 卡在 connecting（对照 KVS sample Common.c：sample 把 answerSessionDescriptionInit
        // 整个存下来再 serialize，不重建）。
        static_assert(sizeof(RtcSessionDescriptionInit) <= kAnswerDescStorageSize,
                      "answer_desc_storage_ too small for RtcSessionDescriptionInit");
        answer_desc_valid_ = false; // 先置无效，全成功后再置 true
        auto *answer = new (answer_desc_storage_) RtcSessionDescriptionInit{};
        ret = createAnswer(pc_, answer);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] createAnswer failed: 0x%08x", kTag, ret);
            return -4;
        }

        ret = setLocalDescription(pc_, answer);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] setLocalDescription failed: 0x%08x", kTag, ret);
            return -5;
        }

        // 在 setLocalDescription 之后再补 m=application 段——pc 内部的 local description
        // 已经按 SDK 生成的（仅 audio/video）生效、ICE 据此 gather，这里只改要发往 viewer
        // 的 SDP 字符串，让它合法、浏览器能 setRemoteDescription。
        {
            std::string sdp(answer->sdp);
            PatchApplicationMediaSection(sdp, offer_sdp.sdp);
            if (sdp.size() < MAX_SESSION_DESCRIPTION_INIT_SDP_LEN) {
                STRNCPY(answer->sdp, sdp.c_str(), MAX_SESSION_DESCRIPTION_INIT_SDP_LEN);
            } else {
                LOGW("[%s] patched SDP too long (%zu bytes), kept original", kTag,
                     sdp.size());
            }
        }

        answer_desc_valid_ = true;
        UINT32 sdp_len =
            (UINT32)STRNLEN(answer->sdp, MAX_SESSION_DESCRIPTION_INIT_SDP_LEN);
        // RtcSessionDescriptionInit 只有 type/useTrickleIce/sdp 三个字段（无 version）。
        // 打印 useTrickleIce 以确认保留了 createAnswer 的设置（重建 struct 会丢成 0）。
        LOGI("[%s] SDP Offer handled, answer len=%u type=%d trickle=%d",
             kTag, sdp_len, (int)answer->type, (int)answer->useTrickleIce);
        return 0;
    }

    int KvsTransport::SendSdpAnswer(const std::string &peer_client_id) {
        if (signaling_handle_ == INVALID_SIGNALING_CLIENT_HANDLE_VALUE) return -1;
        if (!answer_desc_valid_) return -2;

        // 直接复用 HandleSdpOffer 里 createAnswer 写下的整个 RtcSessionDescriptionInit
        // （含 version/useTrickleIce）。重建 struct 会丢字段 → 间歇性 serialize
        // INVALID_ARG(0x5) → answer 发不出。
        auto *answer =
            reinterpret_cast<PRtcSessionDescriptionInit>(answer_desc_storage_);

        SignalingMessage msg = {};
        msg.version = SIGNALING_MESSAGE_CURRENT_VERSION;
        msg.messageType = SIGNALING_MESSAGE_TYPE_ANSWER;
        STRNCPY(msg.peerClientId, peer_client_id.c_str(),
                MAX_SIGNALING_CLIENT_ID_LEN);
        // answer payload 必须是 JSON(对照 sample Common.c:290 serializeSessionDescriptionInit),
        // 裸 SDP 直接发会让 viewer 反序列化失败。
        UINT32 json_len = MAX_SIGNALING_MESSAGE_LEN;
        STATUS sret = serializeSessionDescriptionInit(answer, msg.payload, &json_len);
        if (sret != STATUS_SUCCESS) {
            UINT32 sdp_len =
                (UINT32)STRNLEN(answer->sdp, MAX_SESSION_DESCRIPTION_INIT_SDP_LEN);
            LOGE("[%s] serializeSessionDescriptionInit(answer) failed: 0x%08x "
                 "type=%d trickle=%d sdpLen=%u jsonCap=%u",
                 kTag, sret, (int)answer->type, (int)answer->useTrickleIce, sdp_len,
                 json_len);
            // 打印 answer SDP 全文（按 1000 字节分段）以定位触发 INVALID_ARG 的具体行。
            // 之前只打 first100，看不到尾段 m=application，无法确诊到底哪段内容出问题。
            for (UINT32 off = 0; off < sdp_len; off += 1000) {
                UINT32 n = (sdp_len - off < 1000) ? (sdp_len - off) : 1000;
                LOGE("[%s] answerSdp[%u..%u/%u]: %.*s", kTag, off, off + n, sdp_len,
                     (int)n, answer->sdp + off);
            }
            return -4;
        }
        // 必须用 STRNLEN 而非 serialize 返回的 json_len（对照 sample Common.c:295）。
        // json_len 可能含 null 终止符 → viewer 收到多 1 字节 → JSON 解析失败 → answer 被丢弃
        // → viewer 不知道 master 地址 → nomination 无响应。
        msg.payloadLen = (UINT32)STRNLEN(msg.payload, MAX_SIGNALING_MESSAGE_LEN);
        LOGI("[%s] dbg answer: ver=%u type=%u peer=%s len=%u first100=%.100s", kTag,
             msg.version, msg.messageType, msg.peerClientId, msg.payloadLen, msg.payload);

        STATUS ret = signalingClientSendMessageSync(signaling_handle_, &msg);
        if (ret != STATUS_SUCCESS) {
            LOGE("[%s] signalingClientSendMessageSync(ANSWER) failed: 0x%08x", kTag,
                 ret);
            return -3;
        }

        LOGI("[%s] SDP Answer sent to %s", kTag, peer_client_id.c_str());

        // answer 已成功发出：置 answer_sent_=true 并 flush 之前缓冲的 ICE candidate。
        // 这一步保证 viewer 一定是先收到 answer、再收到 candidate，避免浏览器
        // addIceCandidate 抢在 setRemoteDescription 之前抛 InvalidStateError。
        // 实际发送在锁外执行（signalingClientSendMessageSync 可能阻塞，持锁会卡推流线程）。
        std::vector<std::string> deferred;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            answer_sent_ = true;
            deferred.swap(pending_ice_candidates_);
        }
        for (const auto &c : deferred) {
            LOGI("[%s] Flushing deferred ICE candidate", kTag);
            DoSendIceCandidate(c);
        }
        return 0;
    }

    int KvsTransport::SendIceCandidate(PCHAR candidate_sdp) {
        if (!candidate_sdp) return -2;
        std::string candidate(candidate_sdp);

        // 必须保证 SDP answer 先于任何 ICE candidate 到达 viewer：浏览器收到 candidate 后
        // 会立刻 addIceCandidate，若此刻 setRemoteDescription(answer) 还没 resolve 就抛
        // InvalidStateError: remote description was null。answer 发出前（answer_sent_=false）
        // 在此排队，由 SendSdpAnswer 完成后统一 flush。
        bool defer = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (answer_sent_) {
                defer = false;
            } else {
                pending_ice_candidates_.push_back(candidate);
                defer = true;
                LOGI("[%s] ICE candidate deferred (answer not sent), pending=%zu", kTag,
                     pending_ice_candidates_.size());
            }
        }
        if (defer) return 0;
        return DoSendIceCandidate(candidate);
    }

    int KvsTransport::DoSendIceCandidate(const std::string &candidate) {
        if (signaling_handle_ == INVALID_SIGNALING_CLIENT_HANDLE_VALUE) return -1;
        if (candidate.empty()) return -2;

        SignalingMessage msg = {};
        msg.version = SIGNALING_MESSAGE_CURRENT_VERSION;
        msg.messageType = SIGNALING_MESSAGE_TYPE_ICE_CANDIDATE;
        if (!peer_client_id_.empty()) {
            STRNCPY(msg.peerClientId, peer_client_id_.c_str(),
                    MAX_SIGNALING_CLIENT_ID_LEN);
        }
        msg.payloadLen = (UINT32)STRNLEN(candidate.c_str(), MAX_SIGNALING_MESSAGE_LEN);
        STRNCPY(msg.payload, candidate.c_str(), msg.payloadLen);
        msg.correlationId[0] = '\0';

        STATUS ret = signalingClientSendMessageSync(signaling_handle_, &msg);
        if (ret != STATUS_SUCCESS) {
            LOGW("[%s] signalingClientSendMessageSync(ICE) failed: 0x%08x", kTag,
                 ret);
            return -3;
        }

        return 0;
    }

    static const remote_stream::TransportBackend kKvsBackend{
        "kvs",
        [] { return std::unique_ptr<remote_stream::StreamTransport>(std::make_unique<KvsTransport>()); },
        [] { return std::unique_ptr<remote_stream::ICredentialProvider>(std::make_unique<NullCredentialProvider>()); },
#if defined(RS_ENABLE_TRANSPORT_WEBRTC)
        // 控制通道复用 WebRTC 的 DataChannelControl（当前 stub，未接入 BindControlChannel）
        [] { return std::unique_ptr<remote_stream::IControlChannel>(std::make_unique<DataChannelControl>()); },
#else
        // WebRTC 后端未编译：工厂返回空（IControlChannel 当前未被任何路径调用）
        []() -> std::unique_ptr<remote_stream::IControlChannel> { return nullptr; },
#endif
        [](const YAML::Node &yaml, void *out) {
            KvsConfigParser::Parse(yaml, *static_cast<KvsCfg *>(out));
        },
        nullptr,
        nullptr,
    };
    static const bool kKvsTransportRegistered = [] {
        RegisterTransport("kvs", []() -> std::unique_ptr<StreamTransport> {
            return std::make_unique<KvsTransport>();
        });
        return true;
    }();
    static const bool kKvsRegistered = [] {
        remote_stream::RegisterBackend(kKvsBackend);
        return true;
    }();

} // namespace remote_stream