/**
 * @file mr527_audio_player.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief MR527(Allwinner T527) ALSA 音频播放器封装实现
 * @version 0.1
 * @date 2026-07-07
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "audio/mr527/mr527_audio_player.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#include <alsa/mixer.h>

#include "ld_log.h"

namespace remote_stream {

    namespace {
        constexpr int kIdleCloseMs = 500;
        constexpr uint64_t kStatIntervalFrames = 48000 * 2;
    } // namespace

    Mr527AudioPlayer::Mr527AudioPlayer() = default;

    Mr527AudioPlayer::~Mr527AudioPlayer() { Deinit(); }

    int Mr527AudioPlayer::Init(int sample_rate, int channels, int volume,
                               const std::string &device) {
        if (inited_) return 0;
        if (sample_rate <= 0 || channels <= 0) {
            LOGE("Mr527AudioPlayer::Init 参数非法 rate=%d ch=%d", sample_rate, channels);
            return -1;
        }
        sample_rate_ = sample_rate;
        channels_ = channels;
        volume_.store(std::max(0, std::min(100, volume)));
        device_ = device;

        period_frames_ = static_cast<snd_pcm_uframes_t>(sample_rate_) * 20 / 1000;
        if (period_frames_ == 0) period_frames_ = 256;

        ring_capacity_ = static_cast<size_t>(period_frames_) * static_cast<size_t>(channels_) * 8;
        ring_.assign(ring_capacity_, 0);
        ring_head_ = ring_tail_ = ring_count_ = 0;

        inited_ = true;
        LOGI("Mr527AudioPlayer 初始化完成(按需占用): device=%s %dHz %dch period=%luf",
             device_.c_str(), sample_rate_, channels_, period_frames_);
        return 0;
    }

    int Mr527AudioPlayer::OpenPcm() {
        if (pcm_) return 0;
        int err = snd_pcm_open(&pcm_, device_.c_str(), SND_PCM_STREAM_PLAYBACK, 0);
        if (err < 0) {
            LOGE("snd_pcm_open(\"%s\") 失败: %s", device_.c_str(), snd_strerror(err));
            pcm_ = nullptr;
            return -2;
        }

        snd_pcm_hw_params_t *hw = nullptr;
        snd_pcm_hw_params_alloca(&hw);
        err = snd_pcm_hw_params_any(pcm_, hw);
        if (err < 0) {
            LOGE("snd_pcm_hw_params_any 失败: %s", snd_strerror(err));
            goto fail;
        }
        err = snd_pcm_hw_params_set_access(pcm_, hw, SND_PCM_ACCESS_RW_INTERLEAVED);
        if (err < 0) goto fail_set;
        err = snd_pcm_hw_params_set_format(pcm_, hw, SND_PCM_FORMAT_S16_LE);
        if (err < 0) goto fail_set;
        err = snd_pcm_hw_params_set_channels(pcm_, hw, static_cast<unsigned>(channels_));
        if (err < 0) goto fail_set;
        {
            unsigned rate = static_cast<unsigned>(sample_rate_);
            err = snd_pcm_hw_params_set_rate_near(pcm_, hw, &rate, nullptr);
            if (err < 0) goto fail_set;
            if (static_cast<int>(rate) != sample_rate_) {
                LOGW("ALSA 采样率被就近修正: 请求 %d → 实际 %u", sample_rate_, rate);
            }
            snd_pcm_uframes_t period = period_frames_;
            err = snd_pcm_hw_params_set_period_size_near(pcm_, hw, &period, nullptr);
            if (err < 0) goto fail_set;
            period_frames_ = period;
            snd_pcm_uframes_t buffer = period_frames_ * 4;
            err = snd_pcm_hw_params_set_buffer_size_near(pcm_, hw, &buffer);
            if (err < 0) goto fail_set;
        }
        err = snd_pcm_hw_params(pcm_, hw);
        if (err < 0) goto fail_set;
        err = snd_pcm_prepare(pcm_);
        if (err < 0) {
            LOGE("snd_pcm_prepare 失败: %s", snd_strerror(err));
            goto fail;
        }
        if (SetupMixer(true) != 0) {
            LOGW("SetupMixer(true) 失败，可能无声");
        }
        return 0;

    fail_set:
        LOGE("ALSA hw_params 设置失败: %s", snd_strerror(err));
    fail:
        snd_pcm_close(pcm_);
        pcm_ = nullptr;
        return -3;
    }

    int Mr527AudioPlayer::SetupMixer(bool enable) {
        (void)enable;
        // MR527（Allwinner T527）的音频功放由固件常开控制，SPK/LINEOUT/HPOUT 默认
        // 已使能。此处不再动态开关 mixer（rk3576 需 PA+DAC 切换），仅尝试设置
        // 各输出开关为 On 作为兜底（即使已经是 On 也无需额外操作）。
        snd_mixer_t *mixer = nullptr;
        int err = snd_mixer_open(&mixer, 0);
        if (err < 0) return -1;
        if (snd_mixer_attach(mixer, "default") < 0 && snd_mixer_attach(mixer, "hw:0") < 0) {
            snd_mixer_close(mixer);
            return -2;
        }
        snd_mixer_selem_register(mixer, nullptr, nullptr);
        snd_mixer_load(mixer);
        snd_mixer_selem_id_t *sid = nullptr;
        snd_mixer_selem_id_alloca(&sid);
        const char *controls[] = {"SPK Switch", "LINEOUTL Switch", "LINEOUTR Switch", "HPOUT Switch"};
        for (auto name : controls) {
            snd_mixer_selem_id_set_name(sid, name);
            snd_mixer_elem_t *elem = snd_mixer_find_selem(mixer, sid);
            if (elem) {
                snd_mixer_selem_set_enum_item(elem, SND_MIXER_SCHN_MONO, 1);
            }
        }
        snd_mixer_close(mixer);
        return 0;
    }

    void Mr527AudioPlayer::Deinit() {
        Stop();
        if (pcm_) {
            snd_pcm_drop(pcm_);
            snd_pcm_close(pcm_);
            pcm_ = nullptr;
        }
        ring_.clear();
        ring_.shrink_to_fit();
        ring_capacity_ = ring_head_ = ring_tail_ = ring_count_ = 0;
        inited_ = false;
    }

    void Mr527AudioPlayer::Start() {
        if (!inited_) {
            LOGE("Mr527AudioPlayer 未初始化");
            return;
        }
        if (running_.load()) return;
        running_.store(true);
        worker_ = std::thread(&Mr527AudioPlayer::PlaybackLoop, this);
        LOGI("MR527 播放线程已启动");
    }

    void Mr527AudioPlayer::Stop() {
        if (!worker_.joinable()) {
            running_.store(false);
            return;
        }
        running_.store(false);
        worker_.join();
        if (pcm_) {
            snd_pcm_drop(pcm_);
            snd_pcm_close(pcm_);
            pcm_ = nullptr;
        }
        LOGI("MR527 播放线程已停止 (enqueued=%lu dropped=%lu written=%lu frames)",
             static_cast<unsigned long>(enqueued_), static_cast<unsigned long>(dropped_),
             static_cast<unsigned long>(written_frames_));
    }

    void Mr527AudioPlayer::EnqueuePcm(const int16_t *data, size_t sample_count) {
        if (!running_.load() || data == nullptr || sample_count == 0 || ring_capacity_ == 0) return;
        std::lock_guard<std::mutex> lock(ring_mtx_);
        const int16_t *src = data;
        size_t n = sample_count;
        if (n >= ring_capacity_) {
            src += (n - ring_capacity_);
            n = ring_capacity_;
            ring_head_ = ring_tail_ = ring_count_ = 0;
        } else if (n > ring_capacity_ - ring_count_) {
            size_t drop = n - (ring_capacity_ - ring_count_);
            ring_head_ = (ring_head_ + drop) % ring_capacity_;
            ring_count_ -= drop;
            dropped_ += drop;
        }
        size_t first = std::min(n, ring_capacity_ - ring_tail_);
        std::memcpy(&ring_[ring_tail_], src, first * sizeof(int16_t));
        if (n > first) {
            std::memcpy(&ring_[0], src + first, (n - first) * sizeof(int16_t));
        }
        ring_tail_ = (ring_tail_ + n) % ring_capacity_;
        ring_count_ += n;
        enqueued_ += n;
    }

    void Mr527AudioPlayer::SetVolume(int percent) {
        volume_.store(std::max(0, std::min(100, percent)));
    }

    size_t Mr527AudioPlayer::PopSamples(int16_t *out, size_t want) {
        std::lock_guard<std::mutex> lock(ring_mtx_);
        size_t n = std::min(want, ring_count_);
        size_t first = std::min(n, ring_capacity_ - ring_head_);
        std::memcpy(out, &ring_[ring_head_], first * sizeof(int16_t));
        if (n > first) { std::memcpy(out + first, &ring_[0], (n - first) * sizeof(int16_t)); }
        ring_head_ = (ring_head_ + n) % ring_capacity_;
        ring_count_ -= n;
        return n;
    }

    void Mr527AudioPlayer::ApplyVolume(int16_t *buf, size_t sample_count) {
        int vol = volume_.load();
        if (vol >= 100) return;
        if (vol <= 0) {
            std::memset(buf, 0, sample_count * sizeof(int16_t));
            return;
        }
        for (size_t i = 0; i < sample_count; ++i) {
            int32_t v = (static_cast<int32_t>(buf[i]) * vol) / 100;
            if (v > 32767)
                v = 32767;
            else if (v < -32768)
                v = -32768;
            buf[i] = static_cast<int16_t>(v);
        }
    }

    void Mr527AudioPlayer::PlaybackLoop() {
        auto last_data_ts = std::chrono::steady_clock::now();
        std::vector<int16_t> buf;

        LOGI("MR527 播放循环启动 period=%lu frames（按需占用声卡）",
             static_cast<unsigned long>(period_frames_));

        while (running_.load()) {
            const size_t cur_period = static_cast<size_t>(period_frames_) * channels_;
            if (buf.size() != cur_period) buf.resize(cur_period);

            size_t got = PopSamples(buf.data(), cur_period);

            if (got == 0) {
                if (pcm_) {
                    auto idle_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                       std::chrono::steady_clock::now() - last_data_ts)
                                       .count();
                    if (idle_ms >= kIdleCloseMs) {
                        snd_pcm_drop(pcm_);
                        snd_pcm_close(pcm_);
                        pcm_ = nullptr;
                        LOGI("MR527 空闲 %lldms，已释放声卡", static_cast<long long>(idle_ms));
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                continue;
            }

            if (!pcm_) {
                if (OpenPcm() != 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                    continue;
                }
                LOGI("MR527 收到远端音频，已占用声卡开始播放");
            }
            last_data_ts = std::chrono::steady_clock::now();

            const size_t write_frames = got / channels_;
            ApplyVolume(buf.data(), got);

            snd_pcm_sframes_t frames = snd_pcm_writei(pcm_, buf.data(), write_frames);
            if (frames < 0) {
                int recover_err = snd_pcm_recover(pcm_, static_cast<int>(frames), 1);
                if (recover_err < 0) {
                    LOGW("snd_pcm_writei 失败: %s (%d)，恢复失败: %s (%d)，重开声卡",
                         snd_strerror(static_cast<int>(frames)), static_cast<int>(frames),
                         snd_strerror(recover_err), recover_err);
                    snd_pcm_close(pcm_);
                    pcm_ = nullptr;
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                }
                continue;
            }
            written_frames_ += static_cast<uint64_t>(frames);

            if (written_frames_ % kStatIntervalFrames < period_frames_) {
                LOGI("MR527 播放统计: written=%lu enqueued=%lu dropped=%lu",
                     static_cast<unsigned long>(written_frames_),
                     static_cast<unsigned long>(enqueued_),
                     static_cast<unsigned long>(dropped_));
            }
        }

        LOGI("MR527 播放循环结束");
    }

} // namespace remote_stream
