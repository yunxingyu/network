/**
 * @file app_controller.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 应用主循环控制器：轮询 remote_stream.yaml，编排 token 生命周期、凭证变更检测、
 *        后端热切换、推流启停等全部运行时逻辑。从 main.cpp 抽出以便单独测试。
 * @version 0.1
 * @date 2026-08-08
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "app/app_config.h"
#include "pipeline/stream_pipeline.h"
#include "token_provider.h"

namespace remote_stream {

    /**
     * @brief 应用主循环控制器。
     *
     * 职责：
     *   1. 每秒轮询 remote_stream.yaml（Reload）
     *   2. Token 生命周期管理：即将过期（Pull → 静默续期）、已过期（Pull → 重建）
     *   3. 凭证变更检测：指纹变化 → 区分 token-only 静默续期 vs 全量重启
     *   4. 后端热切换：transport_type 变化 → 重启 pipeline
     *   5. 推流启停：运行意图（IoT 指令 req_id 边沿 / auto_join 调试边沿）→ Init/Start 或 Stop/Fini
     *
     * 线程模型：单线程（main 线程同步调用 Run()），Stop() 可从信号处理函数调用。
     */
    class AppController {
    public:
        /**
         * @brief 构造控制器。
         * @param cfg            已 Load 的配置（引用持有，Run 期间会 Reload）
         * @param token_provider 初始 Token 提供者（由 transport_type 决定）
         * @param force_enable   强制启用推流（CLI -e），忽略 yaml 的 auto_join 字段
         * @param state_sink     状态上报下沉（宿主注入直写物模型）；缺省不注入（仅打日志）
         */
        AppController(AppConfig &cfg,
                      std::unique_ptr<ITokenProvider> token_provider,
                      bool force_enable,
                      std::shared_ptr<IStateSink> state_sink = nullptr);

        ~AppController();

        /// 进入主轮询循环（阻塞直至 Stop() 被调用）。
        void Run();

        /// 通知退出主循环（可从信号处理函数安全调用）。
        void Stop();

        /// 释放 pipeline 等资源（Run 返回后调用）。
        void Fini();

        /// 配置变更即时唤醒（宿主侧调用入口）：event_service 写盘后经
        /// RemoteStreamService → RsDaemon 直调本方法（同进程直连，不再经
        /// EventBus 副本事件回环）。仅 notify，任何线程可安全调用；
        /// Run 循环未运行/已退出时调用无害（自然回落到 1s 轮询）。
        void NotifyConfigChanged() { WakeMainLoop(); }

    private:
        // ── 子步骤（每个方法对应原 main 循环中的一段注释块）──

        /// Token 即将过期时的静默续期（Pull → UpdateToken，不重建连接）
        void HandleTokenPull(int64_t now_ms);

        /// Token 已过期（ERR_TOKEN_EXPIRED）→ Pull 新 token + 重建 pipeline
        void HandleTokenExpired(int64_t now_ms);

        /// 凭证到期前主动刷新（时间驱动，供 KVS STS 等无 SDK 到期回调的后端）
        /// 剩余有效期 <= kCredentialRefreshLeadSec → Fetch 新凭证 → 重建 pipeline
        void HandleCredentialExpiry(int64_t now_ms);

        /// 凭证变更检测：区分 token-only 静默续期 vs 全量重启 vs 后端热切换
        void HandleCredentialChange(const std::string &prev_primary);

        /// 将 Token 提供者对齐到当前配置的 transport：切换后端必须先换 provider
        /// 再拉凭证（旧后端如 KVS 凭证失败时，不能阻塞切换到其他方案）。
        void AlignTokenProviderToTransport();

        /// 确保有凭证可用（配置文件凭证 or 从服务拉取）
        /// @return true 表示已就绪（可继续初始化 pipeline），false 需重试
        bool EnsureCredentials();

        /// 推流启停控制：run_intent_ 且 pipeline 未运行 → Init+Start；意图清除且运行中 → Stop+Fini
        void HandleStreamControl();

        /// 无客户端超时自动停推：断开 → 超过 no_client_timeout_sec → 内存下线（不写盘）。
        /// 后端切换（transport 变化）豁免首次建连窗口：新后端首个客户端连上之前不计时。
        void HandleIdleTimeout();

        // ── 外部依赖 ──
        AppConfig &cfg_;
        std::unique_ptr<ITokenProvider> token_provider_;
        std::shared_ptr<IStateSink> state_sink_; // 状态上报下沉（宿主注入；保生命周期，比 pipeline 活得长）
        StreamPipeline pipeline_;

        // ── 配置 ──
        bool force_enable_;

        // ── 跨迭代持久化状态 ──
        std::string running_transport_; // 上次实际运行的 transport 后端名（超时停推/stop 指令后保留，重启时据此识别后端切换）
        /// 当前 token_provider_ 归属的 transport。NullTokenProvider 的 Name() 恒为
        /// "null"（p2p/self_webrtc/未知后端共用），不能直接与 transport 字符串比较。
        std::string provider_transport_;
        std::string last_token_fp_;     // 上一轮凭证指纹（用于检测变更）
        bool token_from_config_{false}; // token 来自配置文件 → 过期不自动 Pull

        // ── 限流状态 ──
        int64_t last_pull_ts_{0};    // 上次 Token Pull 时间戳（ms）
        int pull_fail_{0};           // Token Pull 连续失败计数
        int64_t last_expired_ts_{0}; // 上次过期恢复时间戳（ms）
        int expired_fail_{0};        // 过期恢复连续失败计数

        // ── 控制 ──
        std::atomic<bool> stop_flag_{false};

        // ── 无客户端超时跟踪 ──
        int64_t idle_since_ms_{0}; // 连续无客户端起始时刻（ms）；0=当前有客户端
        /// 后端切换后的首次建连豁免：true=首个客户端连上之前不计时（首连或意图清除时）
        bool idle_skip_until_connect_{false};
        /// 豁免起始时刻（ms；0=未计时）：豁免超 60s 仍无 viewer → 撤销（防幽灵拉起常驻烧费）
        int64_t idle_exempt_since_ms_{0};

        /// 上一轮已消费的切换指令 req_id（新指令 → 拉起意图 + 豁免 idle 计时）
        std::string last_req_id_;
        /// 内存运行意图：switch/start 指令或 auto_join 调试边沿置位，下线（idle/方案 B）清除。
        /// auto_join 只读（人工调试入口），程序不写盘 → 无双写竞争。
        bool run_intent_{false};
        /// auto_join 调试边沿锁存：true 触发过一次后锁存，改回 false 复位（防无人时反复拉起）
        bool auto_join_latch_{false};

        /// 统一下线：Stop/Fini + 清运行意图（不写盘）。reason 用于日志。
        void ShutdownPipeline(const char *reason);

        // ── 配置变更即时唤醒（毫秒级响应，替代纯 1s 轮询）──
        // event_service 写盘后经 RemoteStreamService → RsDaemon 直调 NotifyConfigChanged()
        // → 本方法 notify 条件变量，Run 循环的 1s 等待被打断 → 立即 Reload 生效。
        // （yaml 轮询仍是事实源；唤醒只是加速器，丢失/重复均无害。）
        void WakeMainLoop();          // notify 条件变量（NotifyConfigChanged / Stop 调用）
        std::mutex wake_mtx_;         // 条件变量配套锁
        std::condition_variable wake_cv_;
        std::atomic<bool> wake_stopped_{false}; // 退出标志：Stop() 置位，作主循环 wait 谓词

        /// 凭证到期前主动刷新的提前量（秒）
        static constexpr int64_t kCredentialRefreshLeadSec = 120;

        /// 初始凭证拉取失败退避时间戳（ms，0=无退避）
        int64_t cred_retry_ts_ms_{0};

        /// 时间驱动凭证刷新连续失败计数 + 上次失败时刻（ms），指数退避用
        int cred_refresh_fails_{0};
        int64_t cred_refresh_fail_ts_ms_{0};

        /// 无凭证且不支持 Pull 诊断日志节流时间戳（ms，60s 一条防刷屏）
        int64_t no_cred_warn_ts_ms_{0};

        /// pipeline Init 连续失败错误日志节流时间戳（ms，60s 一条防刷屏；成功启动后清零）
        int64_t init_fail_log_ts_ms_{0};
    };

} // namespace remote_stream
