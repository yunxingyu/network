/**
 * @file stub_audio_player.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 音频播放器 Stub 实现（host 本地调试）
 * @version 0.1
 * @date 2026-06-26
 * @copyright Copyright (c) {2026} 深圳乐动机人版权所有
 */

#include "audio/host/stub_audio_player.h"

#include "ld_log.h"

namespace remote_stream {

    StubAudioPlayer::StubAudioPlayer() = default;

    StubAudioPlayer::~StubAudioPlayer() {
        Deinit();
    }

    int StubAudioPlayer::Init(int sample_rate, int channels, int volume,
                              const std::string &device) {
        (void)volume;
        (void)device;
        sample_rate_ = sample_rate;
        channels_ = channels;
        inited_ = true;
        LOGI("StubAudioPlayer::Init (host 调试桩) %dHz %dch，不实际发声", sample_rate, channels);
        return 0;
    }

    void StubAudioPlayer::Deinit() {
        inited_ = false;
    }

    void StubAudioPlayer::Start() {
        running_ = true;
        LOGI("StubAudioPlayer::Start (host 调试桩)");
    }

    void StubAudioPlayer::Stop() { running_ = false; }

    void StubAudioPlayer::EnqueuePcm(const int16_t *data, size_t sample_count) {
        (void)data;
        enqueued_ += sample_count;
    }

    void StubAudioPlayer::SetVolume(int percent) {
        (void)percent;
    }

} // namespace remote_stream
