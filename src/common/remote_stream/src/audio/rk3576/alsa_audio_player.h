/**
 * @file alsa_audio_player.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief ALSA 音频播放器封装（RK3576 平台，App→设备 单向语音）
 * @version 0.1
 * @date 2026-06-26
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 *
 * 接收声网 SDK 解码后的 PCM（S16LE），经环形缓冲送 ALSA 喇叭播放。
 * 三段式：SDK 回调线程（EnqueuePcm 非阻塞入队）→ 环形缓冲 → ALSA 播放线程
 * （按声卡节拍 snd_pcm_writei 消费，空闲写 0 防止 underrun）。
 */

#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <stddef.h>
#include <string>
#include <thread>
#include <vector>

#include "audio_player.h"

#include <alsa/asoundlib.h>

namespace remote_stream {

    class AlsaAudioPlayer : public AudioPlayer {
    public:
        AlsaAudioPlayer();
        ~AlsaAudioPlayer() override;

        int Init(int sample_rate, int channels, int volume,
                 const std::string &device) override;
        void Deinit() override;
        void Start() override;
        void Stop() override;
        bool IsRunning() const override { return running_.load(); }
        void EnqueuePcm(const int16_t *data, size_t sample_count) override;
        void SetVolume(int percent) override;

    private:
        void PlaybackLoop();
        // 按需打开声卡并配置 hw_params（仅在收到音频帧时调用，空闲释放以与设备本地音频共存）
        int OpenPcm();
        // 配置/还原播放通路混音器：enable=true 打开 Power Amplifier + DAC Digital 到满幅；
        // false 关闭还原（设备本地音频播放由 carrier 自管，不依赖此处状态）
        int SetupMixer(bool enable);
        // 非阻塞从环形缓冲取最多 want 个样点，返回实际取到的数量
        size_t PopSamples(int16_t *out, size_t want);
        void ApplyVolume(int16_t *buf, size_t sample_count);

        snd_pcm_t *pcm_{nullptr};

        int sample_rate_{48000};
        int channels_{1};
        std::string device_; // ALSA 设备名
        std::atomic<int> volume_{80};

        snd_pcm_uframes_t period_frames_{0}; // 一个写入周期（帧），≈ 20ms

        // 环形缓冲（单位：int16 样点）
        std::vector<int16_t> ring_;
        size_t ring_capacity_{0}; // 容量（样点）
        size_t ring_head_{0};     // 读位置
        size_t ring_tail_{0};     // 写位置
        size_t ring_count_{0};    // 已存样点
        std::mutex ring_mtx_;

        std::thread worker_;
        std::atomic<bool> running_{false};
        bool inited_{false};

        // 统计
        uint64_t enqueued_{0};
        uint64_t dropped_{0};
        uint64_t written_frames_{0};
    };

} // namespace remote_stream
