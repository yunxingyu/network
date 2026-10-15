/**
 * @file audio_player.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 音频播放器抽象接口，屏蔽不同平台音频输出后端的差异
 * @version 0.1
 * @date 2026-06-26
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 *
 * 用于 App→设备 单向语音播放（PRD F5/SC-03）：声网 SDK 解码后的 PCM 经
 * EnqueuePcm 入队，由平台实现负责送到喇叭。详见
 * docs/远程视频流_Agora集成设计.md 第二部分。
 */

#pragma once

#include <cstdint>
#include <stddef.h>
#include <string>

namespace remote_stream {

    class AudioPlayer {
    public:
        virtual ~AudioPlayer() = default;

        /**
         * @brief 打开音频输出设备并配置参数
         * @param sample_rate 采样率（如 48000），须与 App 发流端一致
         * @param channels 声道数（如 1）
         * @param volume 初始音量 0-100
         * @param device ALSA 设备名（如 "default" / "hw:0,0"）
         * @return 0 成功，负数失败
         */
        virtual int Init(int sample_rate, int channels, int volume,
                         const std::string &device) = 0;

        /**
         * @brief 释放设备资源（停止线程在内部完成）
         */
        virtual void Deinit() = 0;

        /**
         * @brief 启动内部播放线程
         */
        virtual void Start() = 0;

        /**
         * @brief 通知播放线程退出并等待其结束
         */
        virtual void Stop() = 0;

        /**
         * @brief 播放线程是否在运行（pipeline RunLoop 据此对齐 Start/Stop，避免重复启停）
         */
        virtual bool IsRunning() const = 0;

        /**
         * @brief 喂入一帧 PCM（S16LE, interleaved）
         *
         * 由声网 SDK 回调线程调用，**必须非阻塞**：内部入环形缓冲后立即返回，
         * 不可在此直接写声卡。Stop 之后调用应安全（直接丢弃）。
         *
         * @param data PCM 样点缓冲
         * @param sample_count int16 样点数（= 字节数 / 2）
         */
        virtual void EnqueuePcm(const int16_t *data, size_t sample_count) = 0;

        /**
         * @brief 设置播放音量（0-100），运行时可调
         */
        virtual void SetVolume(int percent) = 0;
    };

} // namespace remote_stream
