/**
 * @file video_encoder_factory.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 视频编码器工厂，编译期根据平台宏选择具体编码器实现
 * @version 0.1
 * @date 2026-06-25
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <memory>

#include "video_encoder.h"

#if defined(PLATFORM_rk3576)
#include "video/rk3576/mpp_video_encoder.h"
#else
#include "video/mr527/mr527_video_encoder.h"
#endif

namespace remote_stream {

    inline std::unique_ptr<VideoEncoder> CreateVideoEncoder() {
#if defined(PLATFORM_rk3576)
        return std::make_unique<MppVideoEncoder>();
#else
        return std::make_unique<Mr527VideoEncoder>();
#endif
    }

} // namespace remote_stream