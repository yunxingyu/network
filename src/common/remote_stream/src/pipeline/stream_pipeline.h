/**
 * @file stream_pipeline.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 推流流水线，串联视频源、编码器与厂商中立的传输引擎，支持异步启停。
 *        本类不依赖任何厂商 SDK（仅依赖 StreamTransport 接口）。
 * @version 0.1
 * @date 2026-06-29
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <thread>

#include "app/app_config.h"
#include "audio_player.h"
#include "control_channel.h"
#include "pipeline/shm_video_source.h"
#include "pipeline_metrics.h"
#include "registry/audio_registry.h"
#include "registry/codec_registry.h"
#include "state_sink.h"
#include "stream_transport.h"
#include "transport_config.h"
#include "video_encoder.h"

#include "event_bus.h" // EventBus：遥控联动（连接/断开通知 tasks 进/退遥控模式）

namespace remote_stream {

    enum class PipelineState {
        IDLE,
        STREAMING,
        STOPPING,
    };

    /**
     * @brief 把 StreamTransport 的回调分发到编码器/声卡，并跟踪连接状态供 RunLoop gating。
     *        将厂商中立的传输回调翻译成对已有 VideoEncoder / AudioPlayer 接口的调用。
     */
    class PipelineTransportListener : public StreamTransportListener {
    public:
        void BindEncoder(VideoEncoder *encoder);
        void BindAudio(AudioPlayer *audio);
        /// 设 REMB 限幅上限（= 配置 bitrate_bps）；REMB 只降不升，防接收端报高带宽顶爆码率。
        void BindMaxBitrate(int max_bps) { max_bitrate_bps_ = max_bps; }
        /// 设当前传输后端名，供状态上报使用
        void SetTransportName(const std::string &name) { transport_name_ = name; }
        /// 设当前切换指令 req_id（Init 时从配置读入）：随状态上报回显，
        /// 前端据此精确确认「哪一条切换指令」已完成（无需盲等兜底时间）。
        void SetCtlReqId(const std::string &id) { ctl_req_id_ = id; }

        /// 状态上报（连接回调 / Init 完成后调用）：{transport, streaming, viewers, req_id?}
        void ReportState();

        void OnConnected() override;
        void OnReconnecting() override;
        void OnDisconnected() override;
        void OnError(int code, const std::string &msg) override;
        void OnTokenExpired() override;
        void OnAllViewersLeft() override;
        void OnTargetBitrateChanged(int bps) override;
        void OnRequestKeyFrame() override;
        void OnDownstreamAudio(const AudioFrame &frame) override;
        void OnControlMessage(const std::string &msg) override;
        void OnTokenPrivilegeWillExpire() override;

        bool IsConnected() const;
        /// 重建 pipeline（Init）时复位连接状态：清除旧后端残留的 connected 标记，
        /// 避免新后端首个状态回调到来前 IsConnected() 返回旧值（影响上层无客户端计时）。
        void ResetConnectionState() {
            connected_.store(false);
            audio_should_run_.store(false);
        }
        /// 声卡播放器是否应处于运行态（= 是否有观看者）。RunLoop 据此对齐 Start/Stop。
        bool AudioShouldRun() const { return audio_should_run_.load(); }

        /// 绑定 token 续期回调（由 StreamPipeline::Init 设置），供 OnTokenPrivilegeWillExpire 调用。
        void BindTokenRenewer(std::function<int(const std::string &)> renewer) {
            token_renewer_ = std::move(renewer);
        }

        /// 绑定控制通道（由 StreamPipeline::Init 注入）。
        /// 控制消息（OnControlMessage）直接转发给 IControlChannel，pipeline 不再解析业务语义。
        void BindControlChannel(IControlChannel *channel) { control_channel_ = channel; }

        /// 绑定状态上报下沉（由 StreamPipeline::Init 注入）。
        /// ReportState() 产出的 {transport, streaming, viewers, req_id?} JSON 直接交给
        /// 宿主侧 sink 直写物模型，不再经 EventBus 回环（同进程直连）。
        void BindStateSink(IStateSink *sink) { state_sink_ = sink; }

        /// 运行时指标（编码/传输/Token/连接），各回调增量更新
        PipelineMetrics &metrics() { return metrics_; }
        const PipelineMetrics &metrics() const { return metrics_; }

        /// token 即将过期标志：SDK 触发 on_token_privilege_will_expire 后置 true；
        /// 上层获取到新 token 并成功调用 UpdateToken 后置 false。
        bool TokenExpiring() const { return token_expiring_.load(); }
        void SetTokenExpiring(bool v) { token_expiring_.store(v); }

        /// token 已过期标志：SDK 触发 on_error(ERR_TOKEN_EXPIRED=109) 后置 true；
        /// 上层 Pull 新 token 并重建 pipeline 后，随 Init() 清空。
        bool TokenExpired() const { return token_expired_.load(); }
        void SetTokenExpired(bool v) { token_expired_.store(v); }
        /// transport 请求"观众已离开，请完全下线"（省费方案：不留房间/频道）。
        bool ViewerGone() const { return viewer_gone_.load(); }
        void SetViewerGone(bool v) { viewer_gone_.store(v); }

    private:
        VideoEncoder *encoder_{nullptr};
        AudioPlayer *audio_{nullptr};
        int max_bitrate_bps_{0};  // REMB 限幅上限（= 配置 bitrate_bps）；0=不限
        int last_bitrate_bps_{0}; // 上次生效码率（去重，避免 REMB 同值反复重配编码器）
        std::atomic<bool> connected_{false};
        // 声卡播放器期望运行状态：连接时 true、断开时 false。回调线程(SDK)只置标志，
        // RunLoop 线程据此实际 Start()/Stop() 播放器（Stop 需 join 线程、不可在回调里做）。
        std::atomic<bool> audio_should_run_{false};
        std::string transport_name_; // 当前后端名，供状态上报用
        std::string ctl_req_id_;     // 当前切换指令 req_id，随状态上报回显（空则不带该字段）
        // token 续期回调：由 StreamPipeline::Init 绑定，供 OnTokenPrivilegeWillExpire 调用。
        // SDK 线程触发，回调内只做非阻塞操作（reload YAML → UpdateToken）。
        std::function<int(const std::string &)> token_renewer_;
        std::atomic<bool> token_expiring_{false};   // SDK 回调置 true; UpdateToken 成功后置 false
        std::atomic<bool> token_expired_{false};    // on_error(109) 置 true; Init() 成功后清空
        std::atomic<bool> viewer_gone_{false};      // transport 报"观众全离开"（方案 B 下线请求）
        IControlChannel *control_channel_{nullptr}; // 控制通道（后端注入）；控制消息转发至此
        IStateSink *state_sink_{nullptr};           // 状态上报下沉（宿主注入）；nullptr 则仅打日志
        PipelineMetrics metrics_;                   // 运行时指标采集
        int64_t last_idr_req_ms_{-1000000};         // 上次响应关键帧请求的时刻（去抖，防 PLI 风暴）
        // 遥控联动 EventBus：连接/断开时通知 tasks 节点进/退遥控模式（跨进程）。
        std::unique_ptr<EventBus> state_bus_;
    };

    class StreamPipeline {
    public:
        StreamPipeline();
        ~StreamPipeline();

        /**
         * @brief 初始化推流流水线（视频源 + 编码器 + 传输引擎）
         * @param cfg 应用配置
         * @return 0 成功，负数失败
         */
        int Init(const AppConfig &cfg);

        /// 启动后台推流线程
        void Start();

        /// 通知停止推流并等待线程退出
        void Stop();

        /// 释放所有资源（传输引擎、编码器、视频源）
        void Fini();

        /// 查询推流是否正在运行
        bool IsRunning() const;

        /// 查询传输层是否有客户端连接
        bool IsConnected() const { return transport_listener_.IsConnected(); }

        /// 查询当前状态
        PipelineState GetState() const;

        /// token 静默续期：调用传输引擎的 UpdateToken，不断开连接。
        int UpdateToken(const std::string &new_token);

        /// 主动上报一次状态（{transport, streaming, viewers, req_id?}）：
        /// 同方案再切指令（transport 不变、仅 req_id 变化）时由 AppController 调用，回执给前端。
        void ReportState() { transport_listener_.ReportState(); }

        /// 注入状态上报下沉（AppController 构造时调用，须在 Init 之前）。
        void SetStateSink(IStateSink *sink) { transport_listener_.BindStateSink(sink); }

        /// token 是否即将过期（供轮询循环判断是否需要静默续期而非重启 pipeline）
        bool TokenExpiring() const { return transport_listener_.TokenExpiring(); }

        /// transport 请求"观众全离开，完全下线"（省费方案）；Init 成功后清除
        bool ViewerGone() const { return transport_listener_.ViewerGone(); }
        /// AppController 丢弃陈旧 9001 时清标记（见 HandleIdleTimeout）
        void SetViewerGone(bool v) { transport_listener_.SetViewerGone(v); }

        /// token 是否已过期（供轮询循环判断是否需要 Pull 新 token 并重建 pipeline）
        bool TokenExpired() const { return transport_listener_.TokenExpired(); }

    private:
        void RunLoop();

        std::unique_ptr<ShmVideoSource> source_;
        std::unique_ptr<VideoEncoder> encoder_;
        std::unique_ptr<StreamTransport> transport_;
        std::unique_ptr<AudioPlayer> audio_player_;
        PipelineTransportListener transport_listener_;

        AppConfig cfg_;
        int actual_width_{0}; // 视频源实际分辨率（可能因 G2D 旋转路与配置不同）
        int actual_height_{0};
        bool actual_size_confirmed_{false}; // GetActualSize 在 Init 时是否成功拿到真实帧
        int64_t last_pts_us_{0};            // 上一帧实际使用的 PTS（兜底时保证单调递增）
        std::atomic<bool> stop_flag_{false};
        std::atomic<PipelineState> state_{PipelineState::IDLE};
        std::thread worker_;
        bool inited_{false};
    };

} // namespace remote_stream
