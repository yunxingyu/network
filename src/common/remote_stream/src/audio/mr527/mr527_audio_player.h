/**
 * @file mr527_audio_player.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief MR527 (Allwinner T527) ALSA 音频播放器封装（App→设备 单向语音）
 * @version 0.2
 * @date 2026-07-02
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 *
 * 设备实测（10.10.20.69）：声卡 0 = `audiocodec`（sunxi-codec），`/etc/asound.conf`
 * 把 `default` 配成 dmix→hw:audiocodec（S16_LE/48k/2ch/period 960）。模拟输出通路
 * `SPK Switch` / `LINEOUTL,R Switch` / `HPOUT Switch` 由固件常开且满幅，故本播放器
 * **无需像 RK3576 那样 toggle Power Amplifier / DAC Digital**，只开 PCM 播放即可出声；
 * 仅在开卡时 best-effort 把 `SPK Switch`/`LINEOUTL,R Switch` 置 on 做兜底（已开则无副作用）。
 *
 * 与 RK3576 共用同一套 ALSA 引擎思路：SDK 回调线程（EnqueuePcm 非阻塞入队）→ 环形缓冲
 * → ALSA 播放线程（按 period 节拍 snd_pcm_writei 消费，空闲写 0 防 underrun）。
 * 按需占用声卡：收到首帧才 OpenPcm，空闲超阈值 drop+close，让出给设备本地 TTS/提示音。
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

    class Mr527AudioPlayer : public AudioPlayer {
    public:
        Mr527AudioPlayer();
        ~Mr527AudioPlayer() override;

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
        // 打开播放通路：best-effort 把 SPK Switch / LINEOUTL,R Switch 置 on（固件本就常开，
        // 此处仅兜底；enable=false 时为 no-op，绝不关断设备模拟输出）
        int SetupMixer(bool enable);
        // 非阻塞从环形缓冲取最多 want 个样点，返回实际取到的数量
        size_t PopSamples(int16_t *out, size_t want);
        void ApplyVolume(int16_t *buf, size_t sample_count);

        snd_pcm_t *pcm_{nullptr};

        int sample_rate_{48000};
        int channels_{1};
        std::string device_; // ALSA 设备名，默认 "default"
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
