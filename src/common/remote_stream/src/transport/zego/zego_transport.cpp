/**
 * @file zego_transport.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief Zego ExpressVideo 传输后端实现（StreamTransport 接口的 Zego 实现）。
 *
 * 关键设计（对照 Agora 后端）：
 *   - Zego 是 C++ 接口，回调对象（std::shared_ptr<IZegoEventHandler> 等）自带 this 语义，
 *     不需要 Agora 的 conn_id → this 全局映射表。
 *   - 引擎是进程级单例：Init/Fini 全程持静态 EngineMutex，热切换时序串行化。
 *   - 视频走"编码帧注入"（sendCustomVideoCaptureEncodedData）：复用设备 MPP/Cedar
 *     硬件编码器，Zego 只负责传输。约束：首帧必须 SPS+PPS+I 合一、GOP ≤ 2s。
 *   - 观看者语义：onRoomOnlineUserCountUpdate 的人数 -1 为观众数（浏览器纯拉流
 *     不发流，onRoomStreamUpdate 感知不到）→ IsConnected 才为真，杜绝空推。
 *   - 遥控走 Zego IM（onIMRecvBroadcastMessage / onIMRecvCustomCommand），
 *     仅透传原始字符串，业务语义在宿主侧（守红线）。
 * @version 0.1
 * @date 2026-08-15
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "zego_transport.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#include "control_channel.h"
#include "credential_provider.h"
#include "ld_log.h"
#include "registry/stream_transport_registry.h"
#include "transport_backend.h"
#include "transport_config.h"
#include "zego_config.h"
#include "zego_im_control_channel.h"

namespace remote_stream {

    namespace zx = ZEGO::EXPRESS; // 本 .cpp 内的 SDK 命名空间别名

    namespace {

        // 引擎是进程级单例（ZegoExpressSDK::createEngine 全进程仅一个实例）。
        // Init/Fini 串行化，避免热切换（Stop 旧后端 + Init 新后端）时竞争引擎。
        std::mutex &EngineMutex() {
            static std::mutex m;
            return m;
        }

        // ── Annex-B NAL 工具（SPS/PPS 缓存与拼接）───────────────────────────────
        // 编码帧注入要求：每帧 Annex-B；每个 I 帧必须携带 SPS+PPS 且置于帧首，
        // SPS、PPS、I 帧合一帧传输。设备编码器（MPP/Cedar）的 IDR 帧通常自带
        // SPS/PPS 前缀，但不保证——此处做防御：扫描关键帧，无 SPS/PPS 时用缓存拼接。

        constexpr uint8_t kNalTypeSps = 7;
        constexpr uint8_t kNalTypePps = 8;

        // 单调时钟毫秒（登录看门狗 / 日志节流共用）
        int64_t NowMs() {
            return std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now().time_since_epoch())
                .count();
        }

        // 登录看门狗参数：SDK 静默挂起（无结论性房间回调）的兜底超时与轮询周期
        constexpr int64_t kLoginWatchdogTimeoutMs = 30000;
        constexpr int64_t kLoginWatchdogTickMs = 500;
        // 无观众停推去抖：观众闪断（页面刷新/弱网）5s 内回归不拆推流会话。
        constexpr int64_t kStopPublishDelayMs = 5000;

        // 返回各 NAL 的 [载荷起始, NAL 结束) 偏移（不含起始码）
        std::vector<std::pair<size_t, size_t>> SplitAnnexBNals(const uint8_t *d, size_t len) {
            std::vector<std::pair<size_t, size_t>> nals;
            size_t i = 0;
            while (i + 3 < len) {
                size_t start_len = 0;
                if (d[i] == 0 && d[i + 1] == 0 && d[i + 2] == 1) {
                    start_len = 3;
                } else if (i + 4 <= len && d[i] == 0 && d[i + 1] == 0 && d[i + 2] == 0 && d[i + 3] == 1) {
                    start_len = 4;
                }
                if (start_len == 0) {
                    ++i;
                    continue;
                }
                size_t payload = i + start_len;
                // 找下一个起始码
                size_t j = payload;
                size_t next = len;
                for (size_t k = j; k + 3 < len; ++k) {
                    if (d[k] == 0 && d[k + 1] == 0 && (d[k + 2] == 1 || (d[k + 2] == 0 && k + 3 < len && d[k + 3] == 1))) {
                        next = k;
                        break;
                    }
                }
                nals.emplace_back(payload, next);
                i = next;
            }
            return nals;
        }

        // 配置采样率 → Zego 枚举（不支持的值回落 48K）
        zx::ZegoAudioSampleRate ToZegoSampleRate(int rate) {
            switch (rate) {
            case 8000: return zx::ZEGO_AUDIO_SAMPLE_RATE_8K;
            case 16000: return zx::ZEGO_AUDIO_SAMPLE_RATE_16K;
            case 22050: return zx::ZEGO_AUDIO_SAMPLE_RATE_22K;
            case 24000: return zx::ZEGO_AUDIO_SAMPLE_RATE_24K;
            case 32000: return zx::ZEGO_AUDIO_SAMPLE_RATE_32K;
            case 44100: return zx::ZEGO_AUDIO_SAMPLE_RATE_44K;
            case 48000: return zx::ZEGO_AUDIO_SAMPLE_RATE_48K;
            default: return zx::ZEGO_AUDIO_SAMPLE_RATE_48K;
            }
        }

    } // namespace

    // ── Zego 回调实现类（SDK 线程触发 → 转发 owner 方法）────────────────────

    class ZegoTransport::EventHandlerImpl : public zx::IZegoEventHandler {
    public:
        explicit EventHandlerImpl(ZegoTransport *owner) : owner_(owner) {}

        void onDebugError(int error_code, const std::string &func_name,
                          const std::string &info) override {
            owner_->OnDebugError(error_code, func_name, info);
        }
        void onEngineStateUpdate(zx::ZegoEngineState state) override {
            owner_->OnEngineStateUpdate(state);
        }
        void onRoomStateChanged(const std::string &room_id, zx::ZegoRoomStateChangedReason reason,
                                int error_code, const std::string &extended_data) override {
            (void)room_id;
            owner_->OnRoomStateChanged(reason, error_code, extended_data);
        }
        void onRoomStreamUpdate(const std::string &room_id, zx::ZegoUpdateType update_type,
                                const std::vector<zx::ZegoStream> &stream_list,
                                const std::string &extended_data) override {
            (void)room_id;
            (void)extended_data;
            owner_->OnRoomStreamUpdate(update_type, stream_list);
        }
        void onRoomOnlineUserCountUpdate(const std::string &room_id, int count) override {
            (void)room_id;
            owner_->OnRoomOnlineUserCount(count);
        }
        void onPublisherStateUpdate(const std::string &stream_id, zx::ZegoPublisherState state,
                                    int error_code, const std::string &extended_data) override {
            (void)stream_id;
            owner_->OnPublisherStateUpdate(state, error_code, extended_data);
        }
        void onPublisherQualityUpdate(const std::string &stream_id,
                                      const zx::ZegoPublishStreamQuality &quality) override {
            (void)stream_id;
            owner_->OnPublisherQualityUpdate(quality);
        }
        void onRoomTokenWillExpire(const std::string &room_id, int remain_time_second) override {
            (void)room_id;
            owner_->OnRoomTokenWillExpire(remain_time_second);
        }
        void onIMRecvBroadcastMessage(
            const std::string &room_id,
            std::vector<zx::ZegoBroadcastMessageInfo> message_list) override {
            (void)room_id;
            owner_->OnIMBroadcastMessage(message_list);
        }
        void onIMRecvCustomCommand(const std::string &room_id, zx::ZegoUser from_user,
                                   const std::string &command) override {
            (void)room_id;
            (void)from_user;
            owner_->OnIMCustomCommand(command);
        }

    private:
        ZegoTransport *owner_;
    };

    class ZegoTransport::CaptureHandlerImpl : public zx::IZegoCustomVideoCaptureHandler {
    public:
        explicit CaptureHandlerImpl(ZegoTransport *owner) : owner_(owner) {}

        void onStart(zx::ZegoPublishChannel channel) override {
            (void)channel;
            owner_->OnCaptureStart();
        }
        void onStop(zx::ZegoPublishChannel channel) override {
            (void)channel;
            owner_->OnCaptureStop();
        }
        void onEncodedDataTrafficControl(zx::ZegoTrafficControlInfo info,
                                         zx::ZegoPublishChannel channel) override {
            (void)channel;
            owner_->OnEncodedDataTrafficControl(info);
        }
        void onRequestKeyFrame(zx::ZegoPublishChannel channel) override {
            (void)channel;
            owner_->OnRequestKeyFrame();
        }

    private:
        ZegoTransport *owner_;
    };

    class ZegoTransport::AudioHandlerImpl : public zx::IZegoAudioDataHandler {
    public:
        explicit AudioHandlerImpl(ZegoTransport *owner) : owner_(owner) {}

        void onPlayerAudioData(const unsigned char *data, unsigned int data_length,
                               zx::ZegoAudioFrameParam param,
                               const std::string &stream_id) override {
            owner_->OnPlayerAudioData(data, data_length, param, stream_id);
        }

    private:
        ZegoTransport *owner_;
    };

    // ── 生命周期 ────────────────────────────────────────────────────────────

    ZegoTransport::ZegoTransport() = default;

    ZegoTransport::~ZegoTransport() {
        Fini();
    }

    int ZegoTransport::Init(const TransportConfig &cfg, StreamTransportListener *listener) {
        std::lock_guard<std::mutex> lock(EngineMutex());
        return InitLocked(cfg, listener);
    }

    int ZegoTransport::InitLocked(const TransportConfig &cfg, StreamTransportListener *listener) {
        if (inited_) {
            return 0;
        }
        listener_ = listener;
        cfg_ = cfg; // 看门狗重建引擎时复用（backend_config 指向宿主 AppConfig，会话期稳定）

        auto &zego = *static_cast<ZegoCfg *>(cfg.backend_config);

        // 鉴权：app_sign 与 token 至少其一（AppSign 鉴权 / Token 鉴权）
        if (zego.app_id.empty()) {
            LOGE("zego_app_id 为空");
            return -1;
        }
        if (zego.app_sign.empty() && zego.token.empty()) {
            LOGE("zego_app_sign 与 zego_token 均为空（至少其一），见 remote_stream.yaml");
            return -2;
        }
        // 鉴权互斥（Zego 官方：AppSign 与 Token 二选一。混用实测导致 SDK 登录静默挂起、
        // 不回调不报错，且污染其状态缓存使后续所有引擎启动都登录失败）：
        // token 非空走 Token 鉴权，createEngine 不传 appSign。
        const bool use_token_auth = !zego.token.empty();

        app_id_ = zego.app_id;
        // 房间 ID 量产约定：复用设备 SN（观看端 / Token 服务同约定，天然按设备隔离）。
        // 空 = sn（对齐 stream_id 回落做法）；sn 也空则兜底默认房间。
        if (!zego.room_id.empty()) {
            room_id_ = zego.room_id;
        } else if (!cfg.sn.empty()) {
            room_id_ = cfg.sn;
        } else {
            room_id_ = "mga_remote_view";
        }
        // streamID 每设备唯一：未配置时用 "mower_" + sn；sn 也空则退用 room+pid 兜底。
        // 约束：仅 [0-9A-Za-z-_]、<256B。
        if (!zego.stream_id.empty()) {
            stream_id_ = zego.stream_id;
        } else if (!cfg.sn.empty()) {
            stream_id_ = "mower_" + cfg.sn;
        } else {
            stream_id_ = "mower_dev";
        }
        user_id_ = !cfg.sn.empty() ? cfg.sn : stream_id_; // 房间内用户 ID 每设备唯一
        token_ = zego.token;
        sdk_log_dir_ = zego.sdk_log_dir;
        video_width_ = cfg.video.width;   // 注：双摄合并模式实际分辨率更大，
        video_height_ = cfg.video.height; // 帧参数以编码器实际输出为准（v1 用配置值）
        audio_enable_ = cfg.audio.enable;
        audio_sample_rate_ = cfg.audio.sample_rate;

        LOGI("[zego] Init app_id=%s room=%s stream=%s user=%s token_len=%zu auth=%s",
             app_id_.c_str(), room_id_.c_str(), stream_id_.c_str(), user_id_.c_str(),
             token_.size(), use_token_auth ? "token" : "appsign");
        if (use_token_auth && !zego.app_sign.empty()) {
            LOGW("[zego] app_sign 与 token 同时配置，按 Token 鉴权处理（app_sign 已忽略）");
        }

        // 引擎创建前可设置的静态配置：日志 / License（License 仅计费功能需要）
        zx::ZegoLogConfig log_cfg;
        log_cfg.logPath = sdk_log_dir_;
        zx::ZegoExpressSDK::setLogConfig(log_cfg);
        if (!zego.license.empty()) {
            zx::ZegoExpressSDK::setLicense(zego.license);
        }

        zx::ZegoEngineProfile profile;
        profile.appID = static_cast<unsigned int>(std::stoul(app_id_));
        profile.appSign = use_token_auth ? "" : zego.app_sign;
        profile.scenario = zx::ZEGO_SCENARIO_STANDARD_VIDEO_CALL;
        profile.callbackSwitchToMainThread = false;

        // 引擎及所有 SDK 调用统一在 slot.m 下（看门狗重建引擎与 SendVideo 并发安全）
        {
            auto &slot = *engine_slot_;
            std::lock_guard<std::mutex> engine_lock(slot.m);
            event_handler_ = std::make_shared<EventHandlerImpl>(this);
            slot.engine = zx::ZegoExpressSDK::createEngine(profile, event_handler_);
            if (!slot.engine) {
                LOGE("[zego] createEngine 失败（检查 app_id/app_sign）");
                return -3;
            }
            LOGI("[zego] createEngine OK, SDK version=%s", zx::ZegoExpressSDK::getVersion().c_str());

            // 编码帧注入：复用设备 MPP/Cedar 硬编码输出，Zego 只负责传输。
            // 配置为成员持有：SDK 可能保留该指针，栈变量悬垂会引发异常。
            capture_cfg_ = zx::ZegoCustomVideoCaptureConfig{};
            capture_cfg_.bufferType = zx::ZEGO_VIDEO_BUFFER_TYPE_ENCODED_DATA;
            slot.engine->enableCustomVideoCapture(true, &capture_cfg_, zx::ZEGO_PUBLISH_CHANNEL_MAIN);
            capture_handler_ = std::make_shared<CaptureHandlerImpl>(this);
            slot.engine->setCustomVideoCaptureHandler(capture_handler_);

            // 上行音频永久关闭：设备只推视频，不采集麦克风。
            // SDK 默认启用麦克风会把音频轨推上云，ZEGO 按音/视频时长分别计费，
            // 静音音频轨同样计费（实测烧费源头之一）。此处必须无条件执行——
            // 若只放在 audio_enable_ 分支内，audio_enable=false（关对讲）时反而会上行静音音频轨。
            // 放 startAudioDataObserver 之前，媒体引擎启动时不采集上行。
            slot.engine->enableAudioCaptureDevice(false);
            if (audio_enable_) {
                zx::ZegoAudioFrameParam audio_param; // 仅默认构造，字段逐个赋值（无 (rate,channel) 构造）
                audio_param.sampleRate = ToZegoSampleRate(audio_sample_rate_);
                audio_param.channel = (cfg.audio.channels == 2) ? zx::ZEGO_AUDIO_CHANNEL_STEREO
                                                                : zx::ZEGO_AUDIO_CHANNEL_MONO;
                slot.engine->startAudioDataObserver(
                    zx::ZEGO_AUDIO_DATA_CALLBACK_BIT_MASK_PLAYER, audio_param);
                audio_handler_ = std::make_shared<AudioHandlerImpl>(this);
                slot.engine->setAudioDataHandler(audio_handler_);
            }

            // 登录房间（异步；成功由 onRoomStateChanged(LOGINED) 驱动 StartPublish）
            LoginRoom(token_);
        }

        inited_ = true;

        // 登录看门狗：SDK 静默挂起（无回调）时兜底重建引擎（见 WatchdogLoop）。
        // 重建路径下本线程即看门狗自身，线程已 joinable → 复用，不再另起。
        login_ts_ms_.store(NowMs());
        last_room_cb_ms_.store(0);
        watchdog_stop_.store(false);
        if (!watchdog_.joinable()) {
            watchdog_ = std::thread(&ZegoTransport::WatchdogLoop, this);
            LOGI("[zego] 登录看门狗已启动（超时 %lldms）",
                 static_cast<long long>(kLoginWatchdogTimeoutMs));
        }
        return 0;
    }

    void ZegoTransport::LoginRoom(const std::string &token) {
        // 调用方必须已持 slot.m（InitLocked / UpdateToken 均在锁内调用）
        zx::ZegoRoomConfig room_cfg;
        room_cfg.token = token;
        room_cfg.isUserStatusNotify = true;
        engine_slot_->engine->loginRoom(room_id_, zx::ZegoUser(user_id_, user_id_), room_cfg, nullptr);
        login_ts_ms_.store(NowMs()); // 看门狗计时起点（每次发起登录都刷新）
    }

    void ZegoTransport::StartPublish() {
        // 观众回归（viewer_join / count>1）必须无条件取消挂起的停推：
        // 若先判断 publishing_ 再取消，去抖窗口内（断开后 5s）观众重连会被 early return
        // 吞掉，挂起停推照常到期执行 → 设备停推且无新触发点 → 重连永久失败（实测 BUG）。
        // count 广播滞后/可能丢失，看门狗的 count>1 兜底不可依赖。
        stop_publish_ts_ms_.store(0);
        if (publishing_.load() || capture_started_.load()) return;
        LOGI("[zego] StartPublish: 启动异步推流线程 stream=%s", stream_id_.c_str());
        // ★ 必须在独立线程调用 startPublishingStream：官方示例同样如此（Broadcaster 用
        // std::thread 包一层）。在 SDK 回调线程（本线程）直接调用时，SDK 内部会与自身
        // 回调/任务队列同步等待 → 随机自死锁（现场实测：调用后永不返回、onStart/
        // PUBLISHING 永不触发，且 destroyEngine 一并被楔死）。
        // 捕获 engine_slot_ shared_ptr：线程可能晚于 transport 析构结束，槽保证安全。
        const std::string sid = stream_id_;
        auto slot = engine_slot_;
        std::thread([sid, slot] {
            std::lock_guard<std::mutex> engine_lock(slot->m);
            if (!slot->engine) return; // 期间已被 Fini 销毁
            slot->engine->startPublishingStream(sid, zx::ZEGO_PUBLISH_CHANNEL_MAIN);
            // 上行音频永久静音（双保险，与 InitLocked 中 enableAudioCaptureDevice(false) 配套）：
            // 即使采集意外开启，推流也不发送音频数据，杜绝静音音频轨按音频时长计费。
            slot->engine->mutePublishStreamAudio(true, zx::ZEGO_PUBLISH_CHANNEL_MAIN);
            LOGI("[zego] StartPublish: startPublishingStream 已返回 stream=%s", sid.c_str());
        }).detach();
    }

    void ZegoTransport::ScheduleStopPublish(int64_t delay_ms) {
        // 仅登记去抖时间戳，实际停推由看门狗线程执行（该线程生命周期与 transport
        // 一致、Fini join，无 detach 线程的悬垂风险；且 stopPublishingStream 与
        // start 同理不能在 SDK 回调线程直接调用，看门狗线程安全）。
        // 未在推流 / 已有挂起计划时不重复。
        if (!publishing_.load() || stop_publish_ts_ms_.load() != 0) return;
        stop_publish_ts_ms_.store(NowMs() + delay_ms);
    }

    void ZegoTransport::Fini() {
        std::lock_guard<std::mutex> lock(EngineMutex());
        FiniLocked();
    }

    void ZegoTransport::FiniLocked() {
        // 先停看门狗再销毁引擎（看门狗自身调用时跳过 join 自己）
        watchdog_stop_.store(true);
        stop_publish_ts_ms_.store(0); // 取消挂起的停推（线程醒来见 engine=null 退出）
        if (watchdog_.joinable() && std::this_thread::get_id() != watchdog_.get_id()) {
            watchdog_.join();
        }
        if (!inited_.load()) {
            return;
        }
        {
            auto &slot = *engine_slot_;
            std::lock_guard<std::mutex> engine_lock(slot.m);
            if (slot.engine) {
                slot.engine->stopPublishingStream(zx::ZEGO_PUBLISH_CHANNEL_MAIN);
                slot.engine->stopAudioDataObserver();
                slot.engine->logoutRoom(zx::ZegoRoomLogoutCallback{});
                zx::ZegoExpressSDK::destroyEngine(slot.engine, nullptr); // 引擎单例销毁（含回调释放）
                slot.engine = nullptr;
            }
        }
        capture_handler_.reset();
        audio_handler_.reset();
        event_handler_.reset();
        inited_ = false;
        room_connected_ = false;
        publishing_ = false;
        capture_started_ = false;
        online_user_count_ = 0;
        viewer_seen_ = false;
        notified_connected_ = false;
        sps_pps_.clear();
        login_ts_ms_ = 0;
        last_room_cb_ms_ = 0;
        listener_ = nullptr;
    }

    bool ZegoTransport::IsConnected() const {
        // 有观众才推流：已连房 && 采集回调已就绪 && 房间人数 > 1（除自己外有观众）。
        // 浏览器纯拉流不发流，人数由 onRoomOnlineUserCountUpdate 感知（对齐 Agora 按需推流教训）；
        // viewer_seen_（观看端 viewer_join 信令）可在人数周期广播到达前提前满足判定。
        // 注意：不含 publishing_ —— 遥控任务/摄像头/编码器与 SDK 推流建连并行冷启动，
        // 等 PUBLISHING 再起任务会多串行 1~3s（首连 7s 的主因）。
        return inited_.load() && room_connected_.load() && capture_started_.load() && (online_user_count_.load() > 1 || viewer_seen_.load());
    }

    void ZegoTransport::UpdateNotify() {
        bool now = room_connected_.load() && (online_user_count_.load() > 1 || viewer_seen_.load());
        if (now == notified_connected_.exchange(now)) return; // 边沿去抖
        LOGI("[zego] 连接态变化: %s（room=%d pub=%d cap=%d count=%d viewer_seen=%d now=%lldms）",
             now ? "connected" : "disconnected", room_connected_.load(), publishing_.load(),
             capture_started_.load(), online_user_count_.load(), viewer_seen_.load(), NowMs());
        if (!listener_) return;
        if (now)
            listener_->OnConnected();
        else
            listener_->OnDisconnected();
    }

    // ── 视频发送 ────────────────────────────────────────────────────────────

    int ZegoTransport::SendVideo(const VideoPacket &pkt) {
        // slot.m 保护引擎指针：看门狗重建引擎（Fini→Init）与 pipeline 线程并发，
        // 无锁读可能在 destroyEngine 后悬垂。
        auto &slot = *engine_slot_;
        std::lock_guard<std::mutex> engine_lock(slot.m);
        if (!inited_.load() || !slot.engine || !capture_started_.load() || !publishing_.load()) {
            return -1;
        }

        if (video_frame_count_ == 0) {
            LOGI("[zego] 首帧视频注入 SDK（now=%lldms key=%d）", NowMs(), pkt.is_key_frame);
        }
        video_frame_count_++;
        const uint8_t *data = pkt.data;
        size_t len = pkt.len;
        if (pkt.is_key_frame) {
            PrepareKeyFrame(pkt, &data, &len);
        }

        zx::ZegoVideoEncodedFrameParam params;
        params.format = zx::ZEGO_VIDEO_ENCODED_FRAME_FORMAT_ANNEXB;
        params.isKeyFrame = pkt.is_key_frame;
        params.rotation = 0;
        params.width = video_width_;
        params.height = video_height_;
        params.SEIData = nullptr;
        params.SEIDataLength = 0;

        slot.engine->sendCustomVideoCaptureEncodedData(
            data, static_cast<unsigned int>(len), params,
            static_cast<unsigned long long>(pkt.pts_us / 1000),
            zx::ZEGO_PUBLISH_CHANNEL_MAIN);
        return 0;
    }

    void ZegoTransport::PrepareKeyFrame(const VideoPacket &pkt, const uint8_t **data, size_t *len) {
        // 扫描关键帧 NAL：提取/刷新 SPS+PPS 缓存；缺失时用缓存拼接（首帧必须 SPS+PPS+I 合一）
        auto nals = SplitAnnexBNals(pkt.data, pkt.len);
        bool has_sps = false;
        bool has_pps = false;
        std::vector<uint8_t> fresh_sps_pps;
        for (const auto &nal : nals) {
            uint8_t type = pkt.data[nal.first] & 0x1F;
            if (type == kNalTypeSps || type == kNalTypePps) {
                (type == kNalTypeSps ? has_sps : has_pps) = true;
                // 缓存为标准起始码 00 00 00 01 + NAL（含原起始码尾随的 01）
                fresh_sps_pps.insert(fresh_sps_pps.end(), {0, 0, 0, 1});
                fresh_sps_pps.insert(fresh_sps_pps.end(), pkt.data + nal.first,
                                     pkt.data + nal.second);
            }
        }
        if (!fresh_sps_pps.empty()) {
            sps_pps_.swap(fresh_sps_pps); // 关键帧自带 SPS/PPS → 刷新缓存
        }

        if (!has_sps || !has_pps) {
            if (sps_pps_.empty()) {
                LOGW("[zego] 关键帧无 SPS/PPS 且无缓存，直接透传"
                     "（观看端可能花屏，请确认编码器 IDR 前缀 SPS/PPS）");
                return;
            }
            send_scratch_ = sps_pps_;
            send_scratch_.insert(send_scratch_.end(), pkt.data, pkt.data + pkt.len);
            *data = send_scratch_.data();
            *len = send_scratch_.size();
            LOGI("[zego] 关键帧补拼缓存 SPS/PPS（%zu → %zu）", pkt.len, send_scratch_.size());
        }
    }

    // ── Zego 回调分发（SDK 线程；只置原子量 / 转发，绝不做阻塞操作）────────

    void ZegoTransport::OnRoomStateChanged(zx::ZegoRoomStateChangedReason reason,
                                           int error_code, const std::string &extended_data) {
        // 仅在"结论性"回调时刷新看门狗计时：LOGINING/RECONNECTING 是过程态，SDK 若卡在
        // 反复 LOGINING（不报错、不成功、无网络活动）也能在 30s 后触发看门狗兜底。
        switch (reason) {
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_LOGINED:
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_RECONNECTED:
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_LOGIN_FAILED:
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_RECONNECT_FAILED:
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_KICK_OUT:
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_LOGOUT:
            last_room_cb_ms_.store(NowMs());
            break;
        default:
            break;
        }
        switch (reason) {
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_LOGINED:
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_RECONNECTED:
            LOGI("[zego] 房间登录成功（reason=%d），准备推流", static_cast<int>(reason));
            room_connected_ = true;
            StartPublish();
            UpdateNotify();
            break;
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_RECONNECTING:
            room_connected_ = false;
            UpdateNotify();
            if (listener_) listener_->OnReconnecting();
            break;
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_LOGIN_FAILED:
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_RECONNECT_FAILED:
            room_connected_ = false;
            publishing_ = false;
            online_user_count_ = 0;
            UpdateNotify();
            if (listener_) {
                listener_->OnError(error_code,
                                   std::string("[zego] 登录/重连失败: ") + extended_data);
            }
            break;
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_KICK_OUT:
            LOGW("[zego] 被踢出房间（同 ID 异地登录？）");
            room_connected_ = false;
            publishing_ = false;
            online_user_count_ = 0;
            UpdateNotify();
            if (listener_) listener_->OnError(error_code, "[zego] 被踢出房间");
            break;
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_LOGOUT:
            room_connected_ = false;
            // 退房即拆除推流会话：复位 publishing/capture，保证重登后
            // StartPublish() 的 early-return 检查不会吃到上个会话的陈旧标志
            // （UpdateToken 快速退房重登时，LOGINED 可能先于 SDK 的
            // NO_PUBLISH/onStop 回调到达，不复位会卡在"不推流"状态）。
            publishing_ = false;
            capture_started_ = false;
            UpdateNotify(); // UpdateToken 重登期间短暂 OnDisconnected，重登后自动恢复
            break;
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_LOGOUT_FAILED:
            LOGW("[zego] 退房失败 err=%d", error_code);
            break;
        case zx::ZEGO_ROOM_STATE_CHANGED_REASON_LOGINING:
            // 过程态：节流日志便于诊断 SDK 是否在反复重试登录（10s 一条）
            {
                static std::atomic<int64_t> s_last_login_log{0};
                int64_t now = NowMs();
                if (now - s_last_login_log.load() >= 10000) {
                    s_last_login_log.store(now);
                    LOGI("[zego] 登录中（LOGINING）…");
                }
            }
            break;
        default:
            break;
        }
    }

    void ZegoTransport::OnRoomStreamUpdate(zx::ZegoUpdateType update_type,
                                           const std::vector<zx::ZegoStream> &stream_list) {
        for (const auto &s : stream_list) {
            if (s.streamID == stream_id_) continue; // 自身推流回声防御
            auto &slot = *engine_slot_;
            std::lock_guard<std::mutex> engine_lock(slot.m);
            if (!slot.engine) return;
            if (update_type == zx::ZEGO_UPDATE_TYPE_ADD) {
                LOGI("[zego] 远端流上线: %s", s.streamID.c_str());
                if (audio_enable_) {
                    slot.engine->startPlayingStream(s.streamID); // 纯音频拉流（App 上行语音）
                }
            } else {
                LOGI("[zego] 远端流下线: %s", s.streamID.c_str());
                slot.engine->stopPlayingStream(s.streamID);
            }
        }
    }

    void ZegoTransport::OnRoomOnlineUserCount(int count) {
        online_user_count_ = count;
        // 按需推流：ZEGO 按推流时长计费，无观众（仅自己）时停推省费。
        // count 回调在 SDK 线程，stopPublishingStream 与 start 同理不能直接调用，
        // 延时去抖由独立线程执行；有观众时 StartPublish 内部起线程。
        if (count <= 1) {
            viewer_seen_.store(false); // 观众已离房：清入房标志（人数回调为准）
            ScheduleStopPublish(kStopPublishDelayMs);
        } else {
            StartPublish();
        }
        UpdateNotify();
    }

    void ZegoTransport::OnPublisherStateUpdate(zx::ZegoPublisherState state,
                                               int error_code,
                                               const std::string &extended_data) {
        switch (state) {
        case zx::ZEGO_PUBLISHER_STATE_PUBLISHING:
            publishing_ = true;
            LOGI("[zego] 推流状态: PUBLISHING（推流已建立）");
            UpdateNotify();
            break;
        case zx::ZEGO_PUBLISHER_STATE_PUBLISH_REQUESTING:
            publishing_ = false;
            break;
        case zx::ZEGO_PUBLISHER_STATE_NO_PUBLISH:
            publishing_ = false;
            if (error_code != 0) {
                viewer_seen_.store(false); // 推流终态失败：清观众标志，OnDisconnected 停遥控任务
            }
            UpdateNotify();
            if (error_code != 0 && listener_) {
                listener_->OnError(error_code,
                                   std::string("[zego] 推流失败: ") + extended_data);
            }
            break;
        default:
            break;
        }
    }

    void ZegoTransport::OnPublisherQualityUpdate(const zx::ZegoPublishStreamQuality &quality) {
        // SDK 默认 3s 上报一次，节流到 ~10s 打一条（性能基准测量用）
        static std::atomic<int64_t> s_last_log_ms{0};
        int64_t now_ms = NowMs();
        int64_t prev = s_last_log_ms.load();
        if (now_ms - prev < 10000) return;
        s_last_log_ms.store(now_ms);
        LOGI("[zego] publish quality: video=%.0fkbps send=%.1ffps audio=%.0fkbps",
             quality.videoKBPS, quality.videoSendFPS, quality.audioKBPS);
    }

    void ZegoTransport::OnRoomTokenWillExpire(int remain_time_second) {
        LOGI("[zego] token 即将过期（~%ds），通知上层静默续期", remain_time_second);
        if (listener_) listener_->OnTokenPrivilegeWillExpire();
    }

    void ZegoTransport::OnIMBroadcastMessage(
        const std::vector<zx::ZegoBroadcastMessageInfo> &message_list) {
        // 红线：仅透传 UTF-8 字符串给中立层，不含任何业务语义（与 Agora RTM 路径一致），
        // 语义解析（vel/home/exit → EventBus）由宿主侧完成。
        for (const auto &m : message_list) {
            if (m.message.empty()) continue;
            if (HandleViewerJoinSignal(m.message)) continue; // 观众入房信令：消费掉，不透传
            if (listener_) listener_->OnControlMessage(m.message);
        }
    }

    void ZegoTransport::OnIMCustomCommand(const std::string &command) {
        if (command.empty()) return;
        if (HandleViewerJoinSignal(command)) return; // 观众入房信令：消费掉，不透传
        if (listener_) listener_->OnControlMessage(command);
    }

    // 观众入房信令：观看端 loginRoom 成功后定向发送 {"type":"viewer_join"}。
    // 按需推流（count>1 才推）依赖 onRoomOnlineUserCount 周期广播，滞后秒级（实测 1~5s）；
    // 此信令实时触发 StartPublish 消除等待。人数回调仍作兜底（count>1 也会 StartPublish，幂等）。
    // 返回 true = 已消费（不透传给控制通道）。
    bool ZegoTransport::HandleViewerJoinSignal(const std::string &msg) {
        if (msg.find("viewer_join") == std::string::npos) return false;
        LOGI("[zego] 收到观众入房信令，立即推流（人数回调兜底）");
        viewer_seen_.store(true); // 观众已入房：提前满足"有观众"判定，不等人数周期广播
        StartPublish();
        UpdateNotify();
        return true;
    }

    void ZegoTransport::OnPlayerAudioData(const unsigned char *data, unsigned int data_length,
                                          const zx::ZegoAudioFrameParam &param,
                                          const std::string &stream_id) {
        if (!listener_ || !data || data_length == 0) {
            return;
        }
        if (audio_frame_count_ == 0) {
            LOGI("[zego] 收到 App 端音频首帧 stream=%s len=%u", stream_id.c_str(), data_length);
        }
        audio_frame_count_++;
        if (audio_frame_count_ % 1000 == 0) {
            LOGI("[zego] 音频累计 %lu 帧 stream=%s",
                 static_cast<unsigned long>(audio_frame_count_), stream_id.c_str());
        }

        // SDK 回调线程：只做非阻塞转发，绝不在此直接写声卡（由上层 Listener 入队）
        AudioFrame frame;
        frame.pcm = reinterpret_cast<const int16_t *>(data);
        frame.sample_count = data_length / 2;
        frame.sample_rate = static_cast<int>(param.sampleRate); // 枚举值即实际采样率
        frame.channels = static_cast<int>(param.channel);       // MONO=1 / STEREO=2
        listener_->OnDownstreamAudio(frame);
    }

    void ZegoTransport::OnCaptureStart() {
        capture_started_ = true;
        sps_pps_.clear(); // 新推流会话：强制首个关键帧自带 SPS/PPS（防跨会话缓存失效）
        LOGI("[zego] 视频采集回调 onStart（可开始 SendVideo）");
    }

    void ZegoTransport::OnCaptureStop() {
        capture_started_ = false;
        LOGI("[zego] 视频采集回调 onStop");
    }

    void ZegoTransport::OnEncodedDataTrafficControl(const zx::ZegoTrafficControlInfo &info) {
        LOGI("[zego] 码控建议: %dx%d@%d %dkbps", info.width, info.height, info.fps, info.bitrate);
        if (listener_) {
            listener_->OnTargetBitrateChanged(info.bitrate * 1000); // kbps → bps
        }
    }

    void ZegoTransport::OnRequestKeyFrame() {
        LOGI("[zego] SDK 请求关键帧");
        if (listener_) listener_->OnRequestKeyFrame();
    }

    void ZegoTransport::OnEngineStateUpdate(zx::ZegoEngineState state) {
        if (state == zx::ZEGO_ENGINE_STATE_STOP) {
            LOGW("[zego] 引擎已停止（异常？）");
            room_connected_ = false;
            publishing_ = false;
            capture_started_ = false;
            online_user_count_ = 0;
            UpdateNotify();
        }
    }

    void ZegoTransport::OnDebugError(int error_code, const std::string &func_name,
                                     const std::string &info) {
        LOGE("[zego] debug error %d @%s: %s", error_code, func_name.c_str(), info.c_str());
    }

    int ZegoTransport::UpdateToken(const std::string &new_token) {
        if (new_token.empty()) {
            LOGE("[zego] UpdateToken: token 为空");
            return -2;
        }
        std::lock_guard<std::mutex> lock(login_mutex_);
        auto &slot = *engine_slot_;
        std::lock_guard<std::mutex> engine_lock(slot.m);
        if (!inited_.load() || !slot.engine) {
            LOGE("[zego] UpdateToken: 引擎未初始化");
            return -1;
        }
        token_ = new_token;
        // ExpressVideo 房间级无 renewToken 接口：退房重登带新 token（SDK 内部快速重连）
        if (room_connected_.load()) {
            slot.engine->logoutRoom(zx::ZegoRoomLogoutCallback{});
        }
        LoginRoom(new_token);
        LOGI("[zego] token 已静默续期（len=%zu）", new_token.size());
        return 0;
    }

    // ── 登录看门狗（SDK 挂起兜底）────────────────────────────────────────────
    // 现场实测的两种挂起形态（均为 SDK 内部卡死、无任何回调可感知）：
    //   1. 登录挂起：LOGINING 后无任何结论性房间回调（状态缓存污染时表现为此）
    //   2. 推流挂起：LOGINED 已到达，但 startPublishingStream 内部卡死，
    //      onStart/PUBLISHING 永不返回（该设备内核定时器唤醒偶发长延迟，
    //      SDK 同步等待推流就绪事件时被挂住）
    // 看门狗对两者统一兜底：30s 未进入健康态（已连房且推流建立）→ OnError + 重建引擎。
    // 含结论性回调的正常失败（LOGIN_FAILED）会刷新计时，不与 SDK 自身重试路径打架。
    // 重建后仍失败则每 30s 重试一次（概率性自愈：重建后 SDK 内部时序重来），
    // 凭证修复（热加载）后下轮重建自动恢复，无需重启进程。

    void ZegoTransport::WatchdogLoop() {
        while (!watchdog_stop_.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(kLoginWatchdogTickMs));
            if (watchdog_stop_.load()) {
                continue;
            }
            // 按需停推（去抖到期执行）：观众回归（StartPublish 已置 0 取消）则不拆会话。
            // 停推用 publishing_.store(false) 立即生效：防观众回归时 StartPublish 的
            // early-return 吃到停推前的陈旧标志而不再推流。
            int64_t stop_at = stop_publish_ts_ms_.load();
            if (stop_at != 0 && NowMs() >= stop_at) {
                if (stop_publish_ts_ms_.load() == 0) continue; // StartPublish 已取消挂起（观众回归）
                if (online_user_count_.load() > 1) {
                    stop_publish_ts_ms_.store(0); // 去抖期间观众回归
                } else {
                    auto &slot = *engine_slot_;
                    std::lock_guard<std::mutex> engine_lock(slot.m);
                    stop_publish_ts_ms_.store(0);
                    if (!slot.engine || !inited_.load()) continue;
                    publishing_.store(false);
                    capture_started_.store(false); // 同步复位：onStop 回调可能晚到，防 StartPublish 早退
                    slot.engine->stopPublishingStream(zx::ZEGO_PUBLISH_CHANNEL_MAIN);
                    LOGI("[zego] 无观众，已停推（省 ZEGO 计费时长）");
                    // 省费方案 B：产品红线 = 在线也计费，不留房间。停推去抖到期即请求
                    // 上层完全下线（logoutRoom 由 Fini 执行）：经 OnError(9001) → pipeline
                    // viewer_gone → AppController 走原生停推路径（写 enable=false + Stop/Fini）。
                    // 期间观众回归：AWS switch 会立即重建（毫秒级唤醒），不再依赖房间保活。
                    if (listener_) {
                        listener_->OnError(9001, "[zego] 观众全离开，请求完全下线（方案 B）");
                    }
                    continue;
                }
            }
            // 健康态：已连房且推流已建立（PUBLISHING 或采集 onStart 任一到达）；
            // 无观众时按需停推是正常态，不算挂起（否则停推 30s 后会被误判重建引擎，
            // 重建后又会重新推流，形成"推流→停推→重建"循环烧费）。
            if (room_connected_.load() &&
                (online_user_count_.load() <= 1 || publishing_.load() || capture_started_.load())) {
                continue;
            }
            int64_t now = NowMs();
            int64_t login_ts = login_ts_ms_.load();
            int64_t last_cb = last_room_cb_ms_.load();
            if (login_ts == 0) continue;
            if (now - login_ts < kLoginWatchdogTimeoutMs) continue; // 登录还没超时
            // SDK 有结论性回调（LOGIN_FAILED 等正常失败路径）时刷新计时不重建，避免与 SDK
            // 自身重试/上层 token 续期路径打架；仅 inited_ 运行态才采信该刷新，
            // 重建失败后（inited_=false）仍按超时节奏重试。
            if (inited_.load() && now - last_cb < kLoginWatchdogTimeoutMs) continue;
            LOGE("[zego] 推流挂起：room=%d publishing=%d capture=%d（%.0fs 无进展），触发引擎重建",
                 room_connected_.load() ? 1 : 0, publishing_.load() ? 1 : 0,
                 capture_started_.load() ? 1 : 0, (now - login_ts) / 1000.0);
            if (listener_) {
                listener_->OnError(0, "[zego] 推流挂起（SDK 内部卡死），已自动重建引擎");
            }
            RebuildEngine();
        }
    }

    void ZegoTransport::RebuildEngine() {
        // 引擎是进程级单例，重建全程持 EngineMutex（与热切换 Init/Fini 互斥）。
        // 注意 FiniLocked 会置 inited_=false，InitLocked 读 cfg_ 重建（cfg_ 不清除）。
        std::lock_guard<std::mutex> lock(EngineMutex());
        if (watchdog_stop_.load()) {
            return; // 外部已 Fini（停推/热切换会置 stop 并 join 本线程），不再重建
        }
        // 健康态（已连房且推流建立）才跳过：循环检查后恰好推流成功时不拆会话。
        // 注意 room=1 但 publishing/capture=0（startPublishingStream 卡死）必须重建；
        // 无观众（按需停推）不在此列，属正常态。
        if (room_connected_.load() &&
            (online_user_count_.load() <= 1 || publishing_.load() || capture_started_.load())) {
            return;
        }
        StreamTransportListener *l = listener_;
        FiniLocked(); // 看门狗线程自身调用：跳过 join 自己，仅置 stop 标志
        int ret = InitLocked(cfg_, l);
        if (ret != 0) {
            LOGE("[zego] 引擎重建失败 ret=%d（30s 后重试）", ret);
            // 重建失败时 inited_=false：重置计时让看门狗 30s 后再试（凭证修复后自愈）。
            // FiniLocked 已置空 listener_ 并置 stop 标志：恢复 listener_ 供下轮重建使用，
            // 重新武装 stop（外部 Fini 排队在 EngineMutex 外，若随后执行会再次置 stop 并
            // join，无竞争问题）。
            listener_ = l;
            login_ts_ms_.store(NowMs());
            last_room_cb_ms_.store(0);
            watchdog_stop_.store(false);
        }
    }

    // ── 静态初始化期自注册到传输后端注册表 ──────────────────────────────────
    // CMake 的 ENABLE_TRANSPORT_ZEGO=ON 时本 TU 被链接，注册随之生效。
    // 新增 Zego 后端不改任何其他文件（CBB "加目录不改已有代码" 约定）。
    namespace {

        static const remote_stream::TransportBackend kZegoBackend{
            "zego",
            [] { return std::unique_ptr<remote_stream::StreamTransport>(std::make_unique<ZegoTransport>()); },
            [] { return std::unique_ptr<remote_stream::ICredentialProvider>(std::make_unique<NullCredentialProvider>()); },
            [] { return std::unique_ptr<remote_stream::IControlChannel>(std::make_unique<ZegoImControlChannel>()); },
            [](const YAML::Node &yaml, void *out) {
                ZegoConfigParser::Parse(yaml, *static_cast<ZegoCfg *>(out));
            },
            "zego-express-engine",
            nullptr,
        };

        static const bool kZegoTransportRegistered = [] {
            RegisterTransport("zego", []() -> std::unique_ptr<StreamTransport> {
                return std::make_unique<ZegoTransport>();
            });
            return true;
        }();

        static const bool kZegoRegistered = [] {
            remote_stream::RegisterBackend(kZegoBackend);
            return true;
        }();

    } // namespace

} // namespace remote_stream
