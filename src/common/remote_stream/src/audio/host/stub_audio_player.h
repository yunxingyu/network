/**
 * @file stub_audio_player.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 音频播放器 Stub 实现，用于本地（x86 host）编译调试
 * @version 0.1
 * @date 2026-06-26
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include "audio_player.h"

namespace remote_stream {

    class StubAudioPlayer : public AudioPlayer {
    public:
        StubAudioPlayer();
        ~StubAudioPlayer() override;

        int Init(int sample_rate, int channels, int volume,
                 const std::string &device) override;
        void Deinit() override;
        void Start() override;
        void Stop() override;
        bool IsRunning() const override { return running_; }
        void EnqueuePcm(const int16_t *data, size_t sample_count) override;
        void SetVolume(int percent) override;

    private:
        bool inited_{false};
        bool running_{false};
        int sample_rate_{48000};
        int channels_{1};
        uint64_t enqueued_{0};
    };

} // namespace remote_stream
