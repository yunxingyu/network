/**
 * @file stream_pipeline.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 推流流水线实现，串联视频源采集、硬件编码与厂商中立的传输推流，支持异步启停。
 * @version 0.1
 * @date 2026-06-29
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "pipeline/stream_pipeline.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

#include "ld_log.h"
#include "registry/stream_transport_registry.h"

namespace remote_stream {

    namespace {
        std::string JoinNames(const std::vector<std::string> &names) {
            std::string s;
            for (size_t i = 0; i < names.size(); ++i) {
                if (i) s += ",";
                s += names[i];
            }
            return s;
        }

        // 极简 JSON 字段解析，仅服务于固定格式控制消息 {"t":"..","v":int,"w":int}。
        // remote_stream 不依赖 nlohmann::json，避免新增依赖。
        [[maybe_unused]] std::string ParseCtrlType(const std::string &s) {
            const std::string k = "\"t\"";
            auto p = s.find(k);
            if (p == std::string::npos) return "";
            auto c = s.find(':', p + k.size());
            if (c == std::string::npos) return "";
            auto q1 = s.find('"', c);
            if (q1 == std::string::npos) return "";
            auto q2 = s.find('"', q1 + 1);
            if (q2 == std::string::npos) return "";
            return s.substr(q1 + 1, q2 - q1 - 1);
        }
        [[maybe_unused]] bool ParseCtrlInt(const std::string &s, const char *key, int *out) {
            std::string pat = std::string("\"") + key + "\"";
            auto p = s.find(pat);
            if (p == std::string::npos) return false;
            auto c = s.find(':', p + pat.size());
            if (c == std::string::npos) return false;
            size_t i = c + 1;
            while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
            bool neg = false;
            if (i < s.size() && s[i] == '-') {
                neg = true;
                ++i;
            }
            int v = 0;
            bool any = false;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
                v = v * 10 + (s[i] - '0');
                ++i;
                any = true;
            }
            if (!any) return false;
            *out = neg ? -v : v;
            return true;
        }
    } // namespace

    // ---------------------------------------------------------------------------
    // PipelineTransportListener
    // ---------------------------------------------------------------------------
    void PipelineTransportListener::BindEncoder(VideoEncoder *encoder) { encoder_ = encoder; }
    void PipelineTransportListener::BindAudio(AudioPlayer *audio) { audio_ = audio; }

    void PipelineTransportListener::OnConnected() {
        connected_.store(true);
        audio_should_run_.store(true);        // 有观看者 → 让 RunLoop 起声卡播放线程
        // 新会话/重连：编码器码率复位到配置上限，避免继承上一个会话被 BWE 压低后的码率；
        // 本会话随后到达的 REMB/目标码率回调会再按需下调。
        if (encoder_ && max_bitrate_bps_ > 0) {
            last_bitrate_bps_ = max_bitrate_bps_;
            encoder_->SetBitrate(max_bitrate_bps_);
            metrics_.OnBitrateChanged(max_bitrate_bps_);
        }
        if (encoder_) encoder_->RequestIDR(); // 断→连恢复，强制首帧 IDR，避免花屏直到下个 GOP（四后端受益）
        metrics_.OnConnected(std::chrono::duration_cast<std::chrono::microseconds>(
                                 std::chrono::steady_clock::now().time_since_epoch())
                                 .count());
        // 视频连接成功 → 通知 tasks 退出充电/割草模式，进入遥控状态，确保 carrier 产帧。
        // EV_REMOTE_CTRL_CMD 是 task_manager EventDealIdle 的触发器，会调用
        // REMOTE_CTRL_TASK->Start() → 离桩 → 开摄像头 → 帧到共享内存。
        if (!state_bus_) state_bus_ = std::make_unique<EventBus>();
        state_bus_->SendEvent(EV_REMOTE_CTRL_CMD);
        ReportState(); // 上报 streaming=1
    }
    void PipelineTransportListener::OnReconnecting() {
        connected_.store(false);
        metrics_.OnReconnect();
        audio_should_run_.store(false);
        // 重连瞬断，不发送 EV_STOP_REMOTE_CTRL_CMD —— 避免频繁切换遥控状态
        ReportState(); // 上报 streaming=0（重连中视为断开）
    }
    void PipelineTransportListener::OnDisconnected() {
        connected_.store(false);
        audio_should_run_.store(false); // 无观看者 → 让 RunLoop 停声卡、释放占用
        metrics_.OnDisconnected(std::chrono::duration_cast<std::chrono::microseconds>(
                                    std::chrono::steady_clock::now().time_since_epoch())
                                    .count());
        // 视频断开 → 通知 tasks 退出遥控状态，允许恢复充电/割草等正常任务
        if (state_bus_) {
            state_bus_->SendEvent(EV_STOP_REMOTE_CTRL_CMD);
        }
        ReportState(); // 上报 streaming=0
    }

    // 语义错误由 transport 层归一为专用回调（OnTokenExpired / OnAllViewersLeft），
    // 本层不再识别厂商 SDK 错误码；OnError 仅兜底记录未知错误供排障。
    void PipelineTransportListener::OnError(int code, const std::string &msg) {
        LOGW("[Pipeline] transport 错误 code=%d: %s", code, msg.c_str());
    }

    void PipelineTransportListener::OnTokenExpired() {
        // token 已失效 → 标记后由 AppController Pull 新 token 并重建连接
        token_expired_.store(true);
        metrics_.OnTokenExpired();
        LOGW("[Pipeline] token 失效，需 Pull 新 token 并重建连接");
    }

    void PipelineTransportListener::OnAllViewersLeft() {
        // transport 请求完全下线（观众全离开，省费不留云网在线）→ AppController 主动 Stop/Fini
        viewer_gone_.store(true);
        LOGI("[Pipeline] transport 请求完全下线（观众全离开，不留云网在线）");
    }

    void PipelineTransportListener::OnTargetBitrateChanged(int bps) {
        if (!encoder_) return;
        // REMB（接收端带宽估计）只用来"降"——卡在配置上限 bitrate_bps，防接收端报高带宽把编码器
        // 顶到 20+Mbps（实测 REMB 报 28M、编码器被顶到 26M）。想提/降码率改 remote_stream.yaml 的 video_bitrate_bps。
        int raw = bps;
        if (max_bitrate_bps_ > 0 && bps > max_bitrate_bps_) bps = max_bitrate_bps_;
        // 去重：REMB 每秒上报十几次同值，目标没变就不重配编码器（免刷屏 + 免无谓 mpp 重配）。
        if (bps == last_bitrate_bps_) return;
        last_bitrate_bps_ = bps;
        if (raw > bps) LOGI("[Pipeline] REMB %d > 配置上限 %d，限幅为 %d", raw, max_bitrate_bps_, bps);
        encoder_->SetBitrate(bps);
        metrics_.OnBitrateChanged(bps);
    }

    void PipelineTransportListener::OnRequestKeyFrame() {
        if (!encoder_) return;
        // 去抖：接收端 PLI 风暴（实测 Agora 每秒一次）时不必每次插 IDR，否则 I 帧
        // （640×544 约 20~60KB）反复挤占 CBR 码率，P 帧被压得更糊；500ms 内最多一次。
        const int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::steady_clock::now().time_since_epoch())
                                   .count();
        if (now_ms - last_idr_req_ms_ < 500) return;
        last_idr_req_ms_ = now_ms;
        metrics_.OnIdrRequested();
        encoder_->RequestIDR();
    }

    void PipelineTransportListener::OnDownstreamAudio(const AudioFrame &frame) {
        if (audio_) audio_->EnqueuePcm(frame.pcm, frame.sample_count);
    }

    void PipelineTransportListener::OnControlMessage(const std::string &msg) {
        // 控制消息仅透传给 IControlChannel，pipeline 不做业务语义解析。
        // vel/home/exit 解析、限幅常量、EventBus 调度全部在宿主侧 EventBusControlSink 中完成。
        if (control_channel_) {
            control_channel_->OnRemoteCommand(msg);
        }
        // 兼容旧路径：IControlChannel 未注入时仍走 EventBus 直发。
        // TODO(Phase2): 待 RsDaemon 统一注入 IControlChannel 后移除本块。
        else {
            const std::string t = ParseCtrlType(msg);
            auto ensure_bus = [this]() -> EventBus * {
                if (!state_bus_) state_bus_ = std::make_unique<EventBus>();
                return state_bus_.get();
            };
            if (t == "vel") {
                int v = 0, w = 0;
                ParseCtrlInt(msg, "v", &v);
                ParseCtrlInt(msg, "w", &w);
                v = std::max(-400, std::min(400, v));
                w = std::max(-800, std::min(800, w));
                std::string payload = "{\"speed_v\":" + std::to_string(v) +
                                      ",\"speed_w\":" + std::to_string(w) + "}";
                ensure_bus()->SendEvent(EV_REMOTE_CTRL_CMD, payload.c_str(),
                                        static_cast<int32_t>(payload.size()));
            } else if (t == "home") {
                ensure_bus()->SendEvent(EV_START_FIND_CHARGE_CMD);
            } else if (t == "exit") {
                ensure_bus()->SendEvent(EV_STOP_REMOTE_CTRL_CMD);
            } else {
                LOGW("[Pipeline] 未知控制消息: %s", msg.c_str());
            }
            LOGD("[Pipeline] ctrl %s", msg.c_str());
        }
    }

    void PipelineTransportListener::OnTokenPrivilegeWillExpire() {
        token_expiring_.store(true);
        LOGI("[Pipeline] token 即将过期（SDK 回调），需静默续期");
        // 标记过期后，上层轮询循环检测到 token_expiring_ 并 Reload 拿到新 token 时，
        // 优先走 UpdateToken 而非重启 pipeline。
    }

    void PipelineTransportListener::ReportState() {
        // 手拼 JSON，避免引入 nlohmann/json 依赖
        // 直写 DevModelStatus::remote_stream_state（旧路径经总线 → event_service 中转，已删）。
        std::string str = "{\"transport\":\"" + transport_name_ + "\""
                                                                  ",\"streaming\":" +
                          std::to_string(connected_.load() ? 1 : 0) +
                          ",\"viewers\":0";
        // 切换指令回执：新后端 Init 完成后上报，前端据此精确确认切换完成
        if (!ctl_req_id_.empty()) {
            str += ",\"req_id\":\"" + ctl_req_id_ + "\"";
        }
        str += "}";
        if (state_sink_) {
            state_sink_->OnStateReport(str);
        }
        LOGI("[Pipeline] ReportState: %s", str.c_str());
    }

    bool PipelineTransportListener::IsConnected() const {
        return connected_.load();
    }

    // ---------------------------------------------------------------------------
    // StreamPipeline
    // ---------------------------------------------------------------------------
    StreamPipeline::StreamPipeline() = default;

    StreamPipeline::~StreamPipeline() {
        Stop();
        Fini();
    }

    int StreamPipeline::Init(const AppConfig &cfg) {
        if (inited_) {
            return 0;
        }
        cfg_ = cfg;

        source_ = std::make_unique<ShmVideoSource>();
        if (source_->Init(IMAGE_RESIZE_HALF, cfg_.video.merge_enable,
                          cfg_.video.merge_overlap_px, cfg_.video.merge_vshift_px,
                          cfg_.video.merge_align, cfg_.video.merge_align_thresh) != 0) {
            LOGE("ShmVideoSource 初始化失败");
            return -1;
        }

        // 从视频源获取实际分辨率（carrier 已旋转的路会交换宽高），再用真实分辨率初始化编码器。
        // 否则旋转后的 640×544 会被编码器按 544×640 编码，导致花屏。
        //
        // 注意：Init 发生在 app 连接之前，此时 carrier 可能还没开始产帧（carrier 要等
        // EV_REMOTE_CTRL_START 才启动摄像头）。GetActualSize 内部重试 2s，若仍无帧则
        // 先用 config 值初始化编码器；后续帧到达后，RunLoop 里的运行时 mismatch 检测
        // 会在首帧立即用真实尺寸重建编码器（actual_size_confirmed_=false → 不等待 10 帧）。
        actual_width_ = cfg_.video.width;
        actual_height_ = cfg_.video.height;
        actual_size_confirmed_ = false;
        if (source_->GetActualSize(actual_width_, actual_height_) == 0) {
            actual_size_confirmed_ = true;
            if (actual_width_ != cfg_.video.width || actual_height_ != cfg_.video.height) {
                LOGI("视频源实际分辨率 %dx%d 与配置 %dx%d 不同，使用实际分辨率初始化编码器",
                     actual_width_, actual_height_, cfg_.video.width, cfg_.video.height);
            }
        } else {
            LOGW("无法从视频源获取实际分辨率（carrier 尚未产帧），先用配置值 %dx%d 初始化编码器，"
                 "帧到达后立即自动修正",
                 cfg_.video.width, cfg_.video.height);
        }

        encoder_ = CreateVideoEncoder();
        if (encoder_->Init(actual_width_, actual_height_, cfg_.video.fps,
                           cfg_.video.bitrate_bps, cfg_.video.gop,
                           PIXEL_FMT_NV21) != 0) {
            LOGE("VideoEncoder 初始化失败");
            return -2;
        }

        // 构造厂商中立的传输配置视图（厂商配置经 void* 透传，pipeline 不感知）
        TransportConfig tcfg;
        tcfg.name = cfg_.transport_type;
        tcfg.sn = cfg_.sn; // 设备序列号：Zego 用于生成每设备唯一的 streamID/userID
        tcfg.log_level = cfg_.log_level;
        tcfg.video = cfg_.video;
        tcfg.audio = cfg_.audio;
        tcfg.backend_config = cfg_.BackendConfig();

        transport_ = CreateTransport(tcfg.name);
        if (!transport_) {
            LOGE("未知或未编译的传输后端: %s（已注册: %s）",
                 tcfg.name.c_str(), JoinNames(ListTransports()).c_str());
            return -3;
        }

        // 先绑定编码器：建连后可能立即收到 BWE/IDR 反馈，需在 Init 前就绪
        transport_listener_.BindEncoder(encoder_.get());
        transport_listener_.BindMaxBitrate(cfg_.video.bitrate_bps); // REMB 限幅上限 = 配置码率
        transport_listener_.SetTransportName(cfg_.transport_type);  // 状态上报用
        transport_listener_.SetCtlReqId(cfg_.ctl_req_id);           // 切换回执 req_id（状态上报回显）
        // 绑定 token 续期回调：供 OnTokenPrivilegeWillExpire 驱动静默续期
        transport_listener_.BindTokenRenewer([this](const std::string &new_token) -> int {
            if (!transport_) return -1;
            return transport_->UpdateToken(new_token);
        });
        if (transport_->Init(tcfg, &transport_listener_) != 0) {
            LOGE("StreamTransport(%s) 初始化失败", tcfg.name.c_str());
            return -4;
        }

        // 单向语音播放：best-effort，失败不阻断视频推流
        if (cfg_.audio.enable) {
            audio_player_ = CreateAudioPlayer();
            if (audio_player_->Init(cfg_.audio.sample_rate, cfg_.audio.channels,
                                    cfg_.audio.volume, cfg_.audio.device) == 0) {
                transport_listener_.BindAudio(audio_player_.get());
            } else {
                LOGW("AudioPlayer 初始化失败，本次会话仅视频推流（无语音）");
                audio_player_->Deinit();
                audio_player_.reset();
            }
        } else {
            LOGI("音频播放已关闭（audio_enable=0）");
        }

        inited_ = true;
        transport_listener_.SetTokenExpired(false); // 新连接建立，清除过期标记
        transport_listener_.SetViewerGone(false);   // 新连接建立，清除下线请求标记
        transport_listener_.SetTokenExpiring(false);
        // 重建后旧后端的连接状态已无意义：复位，等新后端建连回调重新置位。
        // 否则旧后端连着 → 切换后 IsConnected() 恒 true 抑制无客户端计时；
        // 旧后端断开 → 断开回调时机不定，计时起点漂移。
        transport_listener_.ResetConnectionState();
        // 切换/启动完成立即上报（新后端名 + req_id 回执，streaming=0 尚无观看者）：
        // 前端一键连接据此精确确认切换完成，无需盲等固定兜底时间。
        // kvs 等后端的信令连接在 transport_->Init() 内同步完成，此处上报即代表就绪。
        transport_listener_.ReportState();
        LOGI("StreamPipeline 初始化完成（后端=%s）", tcfg.name.c_str());
        return 0;
    }

    void StreamPipeline::Start() {
        if (worker_.joinable()) {
            LOGW("推流线程已在运行");
            return;
        }
        stop_flag_.store(false);
        state_.store(PipelineState::STREAMING);
        worker_ = std::thread(&StreamPipeline::RunLoop, this);
        // 声卡播放线程不再无条件启动：改为 RunLoop 按 audio_should_run_(连接状态)对齐 Start/Stop，
        // 使客户端断开即释放声卡占用、重连即恢复。
        LOGI("推流线程已启动");
    }

    void StreamPipeline::Stop() {
        if (!worker_.joinable()) {
            // 即便视频线程未起，也要确保音频线程停止
            if (audio_player_) {
                audio_player_->Stop();
            }
            return;
        }
        state_.store(PipelineState::STOPPING);
        stop_flag_.store(true);
        worker_.join();
        // 先停音频播放线程：使 EnqueuePcm 转为丢弃，避免向即将销毁的对象入队
        if (audio_player_) {
            audio_player_->Stop();
        }
        state_.store(PipelineState::IDLE);
        LOGI("推流线程已停止");
    }

    void StreamPipeline::Fini() {
        if (state_.load() != PipelineState::IDLE) {
            Stop();
        }
        if (transport_) {
            transport_->Fini();
            transport_.reset();
        }
        // 声卡在离开频道之后关闭（下行音频回调已随频道离开停止）
        if (audio_player_) {
            audio_player_->Deinit();
            audio_player_.reset();
        }
        if (encoder_) {
            encoder_->Deinit();
            encoder_.reset();
        }
        if (source_) {
            source_->Deinit();
            source_.reset();
        }
        inited_ = false;
        LOGI("StreamPipeline 资源已释放");
    }

    bool StreamPipeline::IsRunning() const {
        return state_.load() == PipelineState::STREAMING && worker_.joinable();
    }

    PipelineState StreamPipeline::GetState() const {
        return state_.load();
    }

    int StreamPipeline::UpdateToken(const std::string &new_token) {
        if (!transport_) {
            LOGE("UpdateToken: transport 未初始化");
            return -1;
        }
        int ret = transport_->UpdateToken(new_token);
        if (ret == 0) {
            transport_listener_.SetTokenExpiring(false);
        }
        return ret;
    }

    void StreamPipeline::RunLoop() {
        if (!inited_) {
            LOGE("流水线未初始化，无法推流");
            state_.store(PipelineState::IDLE);
            return;
        }

        const int interval_ms = 1000 / cfg_.video.fps;
        int frame_count = 0;
        int64_t last_log_ts = 0;
        int consecutive_mismatch = 0; // 帧尺寸连续不匹配计数，触发运行时编码器重建
        int empty_polls = 0;          // 连续取不到帧次数（退避用）
        // 复用编码输出帧对象：data 的 vector 容量跨帧保留，避免每帧堆分配/释放
        // （IDR 20~60KB，P 帧数 KB，20fps 下每秒 20 次 malloc/free）。
        EncodedFrame eframe;

        LOGI("推流循环启动, fps=%d interval=%dms", cfg_.video.fps, interval_ms);

        while (!stop_flag_.load()) {
            auto loop_start = std::chrono::steady_clock::now();

            // 声卡播放器按连接状态对齐：有观看者→Start、无观看者→Stop（释放声卡占用）。
            // 必须放在 IsConnected gate 之前，否则断开时 continue 会跳过此段、声卡停不下来。
            // RunLoop 断开时 100ms 一轮、连接时每帧一轮，对齐延迟 ≤100ms 可接受。
            if (audio_player_) {
                const bool want = transport_listener_.AudioShouldRun();
                const bool is = audio_player_->IsRunning();
                if (want && !is) {
                    audio_player_->Start();
                } else if (!want && is) {
                    audio_player_->Stop();
                }
            }

            if (!transport_->IsConnected()) {
                empty_polls = 0;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }

            if (frame_count < 5) LOGI("[Loop#%d] connected, about to Pop", frame_count);
            VideoFrame vframe;
            int ret = source_->Pop(vframe);
            if (frame_count < 5) {
                LOGI("[Loop#%d] Pop ret=%d w=%d h=%d len=%zu", frame_count, ret,
                     vframe.width, vframe.height, vframe.len);
            }
            if (ret != 0) {
                // 无帧：前几轮 5ms 短等保低延迟；连续多轮无帧（carrier 停帧/相机异常）时
                // 退避到帧周期，避免 5ms 空转白烧 CPU（设备上 sensor_node 长期占满 CPU）。
                if (++empty_polls <= 4) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                } else {
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(std::max(interval_ms, 10)));
                }
                continue;
            }
            empty_polls = 0;

            if (vframe.width != actual_width_ || vframe.height != actual_height_) {
                consecutive_mismatch++;
                // 节流：首次立即报、之后每 30 帧报一次，避免刷屏
                if (consecutive_mismatch == 1 || consecutive_mismatch % 30 == 0) {
                    LOGW("共享内存帧尺寸不匹配: 实际 %dx%d, 期望 %dx%d (连续 %d 次)",
                         vframe.width, vframe.height, actual_width_, actual_height_,
                         consecutive_mismatch);
                }
                // 立即修正条件：Init 时 GetActualSize 失败，config 值未确认 → 首帧立即重建
                // 延迟修正条件：已确认过尺寸但后续发生变化（carrier 重启 / RGA 恢复）→ 等待 10 帧
                bool need_reinit = false;
                if (!actual_size_confirmed_) {
                    need_reinit = true;
                    LOGI("编码器使用 config 兜底尺寸 (%dx%d)，首帧到达 (%dx%d)，立即重建",
                         actual_width_, actual_height_, vframe.width, vframe.height);
                } else if (consecutive_mismatch >= 10) {
                    need_reinit = true;
                    LOGI("帧尺寸持续不匹配 (%d 帧)，用实际分辨率 %dx%d 重建编码器",
                         consecutive_mismatch, vframe.width, vframe.height);
                }
                if (need_reinit) {
                    encoder_->Deinit();
                    encoder_ = CreateVideoEncoder();
                    if (encoder_->Init(vframe.width, vframe.height, cfg_.video.fps,
                                       cfg_.video.bitrate_bps, cfg_.video.gop,
                                       PIXEL_FMT_NV21) == 0) {
                        transport_listener_.BindEncoder(encoder_.get());
                        transport_listener_.BindMaxBitrate(cfg_.video.bitrate_bps);
                        actual_width_ = vframe.width;
                        actual_height_ = vframe.height;
                        actual_size_confirmed_ = true;
                        consecutive_mismatch = 0;
                        LOGI("编码器已用实际分辨率 %dx%d 重建完成", actual_width_, actual_height_);
                        // 强制 IDR，让播放端拿到新分辨率的关键帧
                        encoder_->RequestIDR();
                    } else {
                        LOGE("编码器重建失败，保持当前编码器继续运行（%s）",
                             actual_size_confirmed_ ? "10 帧后重试" : "每帧重试直至成功");
                    }
                }
            } else {
                consecutive_mismatch = 0;
            }

            // PTS 兜底：设备端 time_stamp 来自 IMU 同步时间戳，当 IMU/传感器板异常时
            // 恒为 0（GetCameraTimeStamp 失败），导致每帧 PTS=0，播放端/WebRTC 无法按
            // 时间戳排队而卡死。此处回退到本地单调时钟，确保 PTS 单调递增且有意义。
            int64_t now_us = std::chrono::duration_cast<std::chrono::microseconds>(
                                 std::chrono::steady_clock::now().time_since_epoch())
                                 .count();
            int64_t pts_us = vframe.timestamp_us;
            if (pts_us > 0 && pts_us > last_pts_us_) {
                // 真实同步时间戳有效且递增，优先使用
                pts_us = vframe.timestamp_us;
            } else {
                // 缺失/非法/回退：用本地时钟，并保证严格单调递增（至少 +1000us）
                pts_us = (now_us > last_pts_us_) ? now_us : (last_pts_us_ + 1000);
                if (pts_us <= 0) pts_us = 1000;
            }
            last_pts_us_ = pts_us;

            eframe.data.clear(); // 复用对象：先清空，防编码器提前返回时残留上一帧数据
            const auto enc_start = std::chrono::steady_clock::now();
            ret = encoder_->Encode(vframe.data, vframe.len, pts_us, eframe);
            const int64_t enc_us =
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - enc_start)
                    .count();
            if (frame_count < 5) {
                LOGI("[Loop#%d] Encode ret=%d empty=%d", frame_count, ret,
                     eframe.data.empty() ? 1 : 0);
            }
            if (ret != 0 || eframe.data.empty()) {
                transport_listener_.metrics().OnFrameDropped();
                continue;
            }
            transport_listener_.metrics().OnFrameEncoded(enc_us);
            if (frame_count < 5) {
                LOGI("[Frame#%d] encoded key=%d size=%zu w=%d h=%d len=%zu",
                     frame_count, eframe.is_key_frame, eframe.data.size(), vframe.width,
                     vframe.height, vframe.len);
            }

            VideoPacket pkt;
            pkt.data = eframe.data.data();
            pkt.len = eframe.data.size();
            pkt.is_key_frame = eframe.is_key_frame;
            pkt.fps = cfg_.video.fps;
            pkt.pts_us = eframe.pts_us;
            const int send_ret = transport_->SendVideo(pkt);
            if (send_ret == 0) {
                transport_listener_.metrics().OnFrameSent();
            } else {
                transport_listener_.metrics().OnFrameDropped();
            }
            frame_count++;

            if (now_us - last_log_ts > 2000000) {
                LOGI("已推流 %d 帧, 上帧关键帧=%d, 大小=%zu, 采集队列丢帧=%lld",
                     frame_count, eframe.is_key_frame, eframe.data.size(),
                     static_cast<long long>(source_->QueueLossCount()));
                last_log_ts = now_us;
            }
            // 每 60s dump 一次 PipelineMetrics
            static int64_t last_metrics_ts = 0;
            if (now_us - last_metrics_ts > 60000000) {
                transport_listener_.metrics().DumpLog();
                last_metrics_ts = now_us;
            }

            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::steady_clock::now() - loop_start)
                               .count();
            int sleep_ms = interval_ms - static_cast<int>(elapsed);
            if (sleep_ms > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
            }
        }

        LOGI("推流循环结束, 总帧数=%d", frame_count);
    }

} // namespace remote_stream