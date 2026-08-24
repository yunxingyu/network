/**
 * @file stub_video_encoder.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 视频编码器 Stub 实现，用于本地（x86 host）编译调试
 * @version 0.1
 * @date 2026-06-25
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include "video_encoder.h"

namespace remote_stream {

    class StubVideoEncoder : public VideoEncoder {
    public:
        StubVideoEncoder();
        ~StubVideoEncoder() override;

        int Init(int width, int height, int fps, int bitrate_bps,
                 int gop, PixelFormat format) override;
        void Deinit() override;
        int Encode(const uint8_t *yuv, size_t yuv_len,
                   int64_t pts_us, EncodedFrame &out) override;
        int SetBitrate(int bitrate_bps) override;
        int RequestIDR() override;

    private:
        bool inited_{false};
        int width_{0};
        int height_{0};
        int fps_{0};
        int bitrate_bps_{0};
        int gop_{0};
        int frame_count_{0};
    };

} // namespace remote_stream