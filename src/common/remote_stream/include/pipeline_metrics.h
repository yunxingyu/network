/**
 * @file pipeline_metrics.h
 * @brief PipelineMetrics — 推流流水线运行时指标采集。
 *        在 PipelineTransportListener 各回调中增量更新，每 60s 周期性 dump 日志。
 */

#pragma once

#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>

namespace remote_stream {

    struct PipelineMetrics {
        // ── 编码 ──
        int64_t frames_encoded{0};
        int64_t frames_dropped{0};
        double avg_encode_us{0.0};  // 滑动平均编码耗时（微秒）
        int64_t total_encode_us{0}; // 累计编码时间
        int request_idr_count{0};   // IDR 请求次数

        // ── 传输 ──
        int64_t frames_sent{0};
        int64_t frames_skipped{0}; // 未连接时跳过的帧数
        int32_t current_bitrate_bps{0};
        int32_t remb_limited_count{0}; // REMB 限幅触发次数
        int reconnect_count{0};

        // ── Token ──
        int token_refresh_count{0};
        int token_expire_count{0};

        // ── 连接状态 ──
        int64_t connected_at_us{0}; // 最近连接建立时间
        int64_t disconnected_at_us{0};
        int total_connected_sec{0};

        // ── 累加方法（回调线程安全：仅 atomic / lock-free 场景调用）──

        void OnFrameEncoded(int64_t elapsed_us) {
            frames_encoded++;
            total_encode_us += elapsed_us;
            avg_encode_us = static_cast<double>(total_encode_us) / frames_encoded;
        }
        void OnFrameDropped() { frames_dropped++; }
        void OnFrameSent() { frames_sent++; }
        void OnFrameSkipped() { frames_skipped++; }
        void OnBitrateChanged(int bps) { current_bitrate_bps = bps; }
        void OnRembLimited() { remb_limited_count++; }
        void OnReconnect() { reconnect_count++; }
        void OnTokenRefreshed() { token_refresh_count++; }
        void OnTokenExpired() { token_expire_count++; }
        void OnConnected(int64_t now_us) {
            connected_at_us = now_us;
            disconnected_at_us = 0;
        }
        void OnDisconnected(int64_t now_us) {
            disconnected_at_us = now_us;
            if (connected_at_us > 0) {
                total_connected_sec += static_cast<int>((now_us - connected_at_us) / 1000000);
            }
        }
        void OnIdrRequested() { request_idr_count++; }

        /// 周期上报（日志 + 可选 EventBus）
        void DumpLog() const;
    };

} // namespace remote_stream
