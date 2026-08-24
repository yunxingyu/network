/**
 * @file audio_decode.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 下行音频（PCMU/μ-law）解码 + 8kHz→48kHz 重采样公共实现。
 *        KVS 和 libdatachannel 两后端共享，避免代码重复。不做 Opus（设备库
 *        libkvsWebrtcClient.a 无 opus_decode 符号，引 libopus 需交叉编译）。
 * @version 0.1
 * @date 2026-07-23
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 *
 * 用法：
 *   uint8_t mulaw[160];               // μ-law 包（20ms @ 8kHz）
 *   int16_t pcm48[960];               // 输出缓冲（20ms @ 48kHz）
 *   int16_t last = 0;                 // 跨包锚点（首包传 0）
 *   DecodePcmu(mulaw, 160, pcm48, &last);
 *
 * G.711 μ-law 参考：RFC 3551 §4.5 / ITU-T G.711
 * 重采样用线性插值：对 8kHz→48kHz 6x 整数比升采样，线性插值无过冲无振铃，
 * 比 Catmull-Rom 三次插值更干净（后者对语音瞬态产生 ~10-25% 过冲→预回声）。
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace remote_stream {

    // 上行采样比：8000 Hz → 48000 Hz
    constexpr int kAudioUpRatio = 6;

    /// G.711 μ-law → 16-bit PCM（公式法，零依赖，RFC 3551）
    inline int16_t MulawToLinear(uint8_t u) noexcept {
        u = ~u;
        int sign = (u & 0x80) ? -1 : 1;
        int exponent = (u >> 4) & 0x07;
        int mantissa = u & 0x0F;
        int sample = (((mantissa << 3) + 0x84) << exponent) - 0x84;
        return static_cast<int16_t>(sign * sample);
    }

    /**
     * @brief 将 μ-law 包解码并重采样到 48kHz。
     *
     * @param mulaw      输入 μ-law 字节序列
     * @param n_in       μ-law 字节数（= 8kHz 样点数）
     * @param pcm48_out  输出缓冲，容量须 >= n_in * kAudioUpRatio
     * @param last_in    跨包锚点：[in/out] 上一包末样本（首包传 0）。内部更新为当前包末样本。
     */
    inline void DecodePcmu(const uint8_t *mulaw, size_t n_in,
                           int16_t *pcm48_out, int16_t *last_in) noexcept {
        if (n_in == 0) return;

        // Stage 1: μ-law → S16 8kHz
        // 用固定数组避免 vector 分配（每帧都调此函数，栈比堆快）
        // 最多 320 字节 = 40ms @ 8kHz，栈上足够
        constexpr size_t kMaxIn = 320;
        int16_t pcm8[kMaxIn];
        size_t n = std::min(n_in, kMaxIn);
        for (size_t i = 0; i < n; ++i) {
            pcm8[i] = MulawToLinear(mulaw[i]);
        }

        // Stage 2: 线性插值 8k → 48k
        // 对每对相邻样点插 6 点：i=0 时从 last_in 到 pcm8[0]（包边界连续），
        // 之后从 pcm8[i-1] 到 pcm8[i]。无过冲/无振铃（Catmull-Rom 三次插值对
        // 语音瞬态有 ~10-25% 过冲，实测手机端产生"震荡回音"预回声）。
        // 总输出 = n * kAudioUpRatio 样点。
        size_t oi = 0;
        for (size_t i = 0; i < n; ++i) {
            int16_t s0 = (i == 0) ? *last_in : pcm8[i - 1];
            int16_t s1 = pcm8[i];
            for (int j = 0; j < kAudioUpRatio; ++j) {
                pcm48_out[oi++] = static_cast<int16_t>(
                    s0 + (static_cast<int32_t>(s1 - s0) * j) / kAudioUpRatio);
            }
        }

        *last_in = (n > 0) ? pcm8[n - 1] : *last_in;
    }

} // namespace remote_stream
