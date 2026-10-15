/**
 * @file alsa_audio_player.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief ALSA 音频播放器封装实现（RK3576 平台）
 * @version 0.2
 * @date 2026-06-26
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 *
 * v0.2：改为"按需占用"声卡。只在收到远端音频帧时才打开 PCM，空闲超过阈值
 * 即 drop+close 释放，避免与设备本地 TTS/提示音抢占同一声卡。
 * v0.3：不再读写 mixer（Power Amplifier / DAC Digital）。二者由内核 DAPM 跟随
 * PCM 流自动开关，手动写会导致设备本地语音被静音。
 */

#include "audio/rk3576/alsa_audio_player.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#include "ld_log.h"

namespace remote_stream {

    namespace {
        // 空闲多久后释放声卡（ms）。短于该时长内的连续帧不反复开关声卡。
        constexpr int kIdleCloseMs = 500;
        // 播放线程每轮统计日志的间隔（写入帧数）
        constexpr uint64_t kStatIntervalFrames = 48000 * 2; // 约每 2 秒一次（48k）
    } // namespace

    AlsaAudioPlayer::AlsaAudioPlayer() = default;

    AlsaAudioPlayer::~AlsaAudioPlayer() {
        Deinit();
    }

    int AlsaAudioPlayer::Init(int sample_rate, int channels, int volume,
                              const std::string &device) {
        if (inited_) {
            return 0;
        }
        if (sample_rate <= 0 || channels <= 0) {
            LOGE("AlsaAudioPlayer::Init 参数非法 rate=%d ch=%d", sample_rate, channels);
            return -1;
        }

        sample_rate_ = sample_rate;
        channels_ = channels;
        volume_.store(std::max(0, std::min(100, volume)));
        device_ = device;

        // 周期 ≈ 20ms（帧），用于环形缓冲容量与单次写入粒度估算
        period_frames_ = static_cast<snd_pcm_uframes_t>(sample_rate_) * 20 / 1000;
        if (period_frames_ == 0) period_frames_ = 256;

        // 环形缓冲容量：8 周期（≈160ms），溢出时丢最旧帧
        ring_capacity_ = static_cast<size_t>(period_frames_) * static_cast<size_t>(channels_) * 8;
        ring_.assign(ring_capacity_, 0);
        ring_head_ = ring_tail_ = ring_count_ = 0;

        // 不在此处打开声卡——改为收到音频帧后按需打开（OpenPcm），空闲释放，
        // 与设备本地音频共存。
        inited_ = true;
        LOGI("AlsaAudioPlayer 初始化完成(按需占用): device=%s %dHz %dch period=%luf",
             device_.c_str(), sample_rate_, channels_, period_frames_);
        return 0;
    }

    int AlsaAudioPlayer::OpenPcm() {
        if (pcm_) {
            return 0;
        }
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
        // 不写 mixer：RK3576 DSM 声卡的 Power Amplifier / DAC Digital Volume 由内核
        // DAPM 跟随 PCM 流自动开关（open → PA=On/DAC=250，close → Off/0，实测 aplay /
        // mpg123 同样如此）。此前手动写 mixer 在退出/空闲时会把功放关掉，导致正在
        // 播放的设备本地语音被静音。
        return 0;

    fail_set:
        LOGE("ALSA hw_params 设置失败: %s", snd_strerror(err));
    fail:
        snd_pcm_close(pcm_);
        pcm_ = nullptr;
        return -3;
    }

    void AlsaAudioPlayer::Deinit() {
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

    void AlsaAudioPlayer::Start() {
        if (!inited_) {
            LOGE("AlsaAudioPlayer 未初始化，无法 Start");
            return;
        }
        if (running_.load()) {
            return;
        }
        running_.store(true);
        worker_ = std::thread(&AlsaAudioPlayer::PlaybackLoop, this);
        LOGI("ALSA 播放线程已启动");
    }

    void AlsaAudioPlayer::Stop() {
        if (!worker_.joinable()) {
            running_.store(false);
            return;
        }
        running_.store(false);
        // 播放线程空闲时不持有声卡、只在 PopSamples（非阻塞）或 sleep(20ms)，
        // 故 join 最多等一个 period 即可返回。
        worker_.join();
        if (pcm_) {
            // 只关 PCM：功放由内核 DAPM 随流关闭自动复位，不写 mixer（见 OpenPcm 注释）
            snd_pcm_drop(pcm_);
            snd_pcm_close(pcm_);
            pcm_ = nullptr;
        }
        LOGI("ALSA 播放线程已停止 (enqueued=%lu dropped=%lu written=%lu frames)",
             static_cast<unsigned long>(enqueued_), static_cast<unsigned long>(dropped_),
             static_cast<unsigned long>(written_frames_));
    }

    void AlsaAudioPlayer::EnqueuePcm(const int16_t *data, size_t sample_count) {
        if (!running_.load() || data == nullptr || sample_count == 0 || ring_capacity_ == 0) {
            return;
        }

        std::lock_guard<std::mutex> lock(ring_mtx_);

        const int16_t *src = data;
        size_t n = sample_count;

        // 输入超过容量：只保留最后 ring_capacity_ 个样点
        if (n >= ring_capacity_) {
            src += (n - ring_capacity_);
            n = ring_capacity_;
            ring_head_ = ring_tail_ = ring_count_ = 0;
        } else if (n > ring_capacity_ - ring_count_) {
            // 容量不足：丢最旧帧腾位（保证低延迟，不阻塞回调）
            size_t drop = n - (ring_capacity_ - ring_count_);
            ring_head_ = (ring_head_ + drop) % ring_capacity_;
            ring_count_ -= drop;
            dropped_ += drop;
        }

        // 环形写入 n 个样点
        size_t first = std::min(n, ring_capacity_ - ring_tail_);
        std::memcpy(&ring_[ring_tail_], src, first * sizeof(int16_t));
        if (n > first) {
            std::memcpy(&ring_[0], src + first, (n - first) * sizeof(int16_t));
        }
        ring_tail_ = (ring_tail_ + n) % ring_capacity_;
        ring_count_ += n;
        enqueued_ += n;
    }

    void AlsaAudioPlayer::SetVolume(int percent) {
        volume_.store(std::max(0, std::min(100, percent)));
    }

    size_t AlsaAudioPlayer::PopSamples(int16_t *out, size_t want) {
        std::lock_guard<std::mutex> lock(ring_mtx_);
        size_t n = std::min(want, ring_count_);
        size_t first = std::min(n, ring_capacity_ - ring_head_);
        std::memcpy(out, &ring_[ring_head_], first * sizeof(int16_t));
        if (n > first) {
            std::memcpy(out + first, &ring_[0], (n - first) * sizeof(int16_t));
        }
        ring_head_ = (ring_head_ + n) % ring_capacity_;
        ring_count_ -= n;
        return n;
    }

    void AlsaAudioPlayer::ApplyVolume(int16_t *buf, size_t sample_count) {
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

    void AlsaAudioPlayer::PlaybackLoop() {
        std::vector<int16_t> buf(static_cast<size_t>(period_frames_) * channels_);
        auto last_data_ts = std::chrono::steady_clock::now();

        LOGI("ALSA 播放循环启动 period=%lu frames（按需占用声卡）",
             static_cast<unsigned long>(period_frames_));

        while (running_.load()) {
            // PopSamples 返回实际可取到的 int16_t 样点数。不补零：
            //   - 有数据→按实际帧数写入 ALSA（ALSA 接受任意 ≤ buffer 的写大小）
            //   - 无数据→走空闲处理
            // 这样消费者永不掉队，ring buffer 不堆积、不溢出丢帧。
            const size_t cur_period = static_cast<size_t>(period_frames_) * channels_;
            if (buf.size() != cur_period) {
                buf.resize(cur_period);
            }
            size_t got = PopSamples(buf.data(), cur_period);

            if (got == 0) {
                // 空闲：声卡开着且超过阈值 → drop+close 释放，供设备本地音频使用
                if (pcm_) {
                    auto idle_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                       std::chrono::steady_clock::now() - last_data_ts)
                                       .count();
                    if (idle_ms >= kIdleCloseMs) {
                        // 只关 PCM，不写 mixer：写 PA=Off/DAC=0 会把设备本地语音一起静音
                        snd_pcm_drop(pcm_);
                        snd_pcm_close(pcm_);
                        pcm_ = nullptr;
                        LOGI("ALSA 空闲 %lldms，已释放声卡（让出给设备本地音频）",
                             static_cast<long long>(idle_ms));
                    }
                }
                // 无数据不占声卡，短暂休眠（≈一个 period）
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                continue;
            }

            // 有数据：按需打开声卡（period_frames_ 可能在 OpenPcm 中被 hw_params 就近修正，
            // 下次循环 buf 会 resize 对齐。本次用 PopSamples 取到的实际数据量写入即可）。
            if (!pcm_) {
                if (OpenPcm() != 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                    continue;
                }
                LOGI("ALSA 收到远端音频，已占用声卡开始播放");
            }
            last_data_ts = std::chrono::steady_clock::now();

            // 按实际取的样点数写入，不补零、不强制对齐 period。ALSA snd_pcm_writei
            // 接受任意 ≤ buffer size 的帧数。写不完一周期时下一轮很快补上。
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
                LOGI("ALSA 播放统计: written=%lu enqueued=%lu dropped=%lu",
                     static_cast<unsigned long>(written_frames_),
                     static_cast<unsigned long>(enqueued_),
                     static_cast<unsigned long>(dropped_));
            }
        }

        LOGI("ALSA 播放循环结束");
    }

} // namespace remote_stream
