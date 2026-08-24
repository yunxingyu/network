/**
 * @file audio_player_factory.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 音频播放器工厂，编译期根据平台宏选择具体播放器实现
 * @version 0.1
 * @date 2026-06-26
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <memory>

#include "audio_player.h"

#if defined(PLATFORM_rk3576)
#include "audio/rk3576/alsa_audio_player.h"
#elif defined(PLATFORM_mr527)
#include "audio/mr527/mr527_audio_player.h"
#else
#include "audio/host/stub_audio_player.h"
#endif

namespace remote_stream {

    inline std::unique_ptr<AudioPlayer> CreateAudioPlayer() {
#if defined(PLATFORM_rk3576)
        return std::make_unique<AlsaAudioPlayer>();
#elif defined(PLATFORM_mr527)
        return std::make_unique<Mr527AudioPlayer>();
#else
        return std::make_unique<StubAudioPlayer>();
#endif
    }

} // namespace remote_stream
