/**
 * @file stub_video_encoder.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 视频编码器 Stub 实现，用于本地（x86 host）编译调试
 * @version 0.1
 * @date 2026-06-25
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "stub_video_encoder.h"

#include "ld_log.h"

namespace remote_stream {

    StubVideoEncoder::StubVideoEncoder() = default;

    StubVideoEncoder::~StubVideoEncoder() {
        Deinit();
    }

    int StubVideoEncoder::Init(int width, int height, int fps, int bitrate_bps,
                               int gop, PixelFormat format) {
        (void)format;
        if (inited_) {
            return 0;
        }
        width_ = width;
        height_ = height;
        fps_ = fps;
        bitrate_bps_ = bitrate_bps;
        gop_ = gop;
        inited_ = true;
        LOGI("StubVideoEncoder 初始化完成: %dx%d @%dfps %dbps gop=%d",
             width_, height_, fps_, bitrate_bps_, gop_);
        return 0;
    }

    void StubVideoEncoder::Deinit() {
        inited_ = false;
        frame_count_ = 0;
    }

    int StubVideoEncoder::Encode(const uint8_t *yuv, size_t yuv_len,
                                 int64_t pts_us, EncodedFrame &out) {
        (void)yuv;
        (void)yuv_len;
        if (!inited_) {
            return -1;
        }

        out.data.resize(16, 0);
        out.is_key_frame = (frame_count_ % gop_ == 0);
        out.pts_us = pts_us;
        frame_count_++;

        if (out.is_key_frame) {
            LOGI("StubVideoEncoder 产生关键帧, frame_count=%d", frame_count_);
        }
        return 0;
    }

    int StubVideoEncoder::SetBitrate(int bitrate_bps) {
        if (!inited_ || bitrate_bps <= 0) {
            return -1;
        }
        bitrate_bps_ = bitrate_bps;
        LOGI("StubVideoEncoder 码率更新为 %d bps", bitrate_bps_);
        return 0;
    }

    int StubVideoEncoder::RequestIDR() {
        if (!inited_) {
            return -1;
        }
        LOGI("StubVideoEncoder 请求 IDR 关键帧");
        return 0;
    }

} // namespace remote_stream