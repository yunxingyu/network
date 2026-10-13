/**
 * @file video_encoder.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 视频编码器抽象接口，屏蔽不同硬件平台编码器的差异
 * @version 0.1
 * @date 2026-06-25
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <stddef.h>
#include <vector>

namespace remote_stream {

    struct EncodedFrame {
        std::vector<uint8_t> data;
        bool is_key_frame{false};
        int64_t pts_us{0};
    };

    enum PixelFormat {
        PIXEL_FMT_NV21 = 0,
        PIXEL_FMT_NV12 = 1,
    };

    class VideoEncoder {
    public:
        virtual ~VideoEncoder() = default;

        virtual int Init(int width, int height, int fps, int bitrate_bps,
                         int gop, PixelFormat format) = 0;
        virtual void Deinit() = 0;
        virtual int Encode(const uint8_t *yuv, size_t yuv_len,
                           int64_t pts_us, EncodedFrame &out) = 0;
        virtual int SetBitrate(int bitrate_bps) = 0;
        virtual int RequestIDR() = 0;
    };

} // namespace remote_stream