/**
 * @file mpp_video_encoder.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief Rockchip MPP 硬件 H.264 视频编码器封装（RK3576 平台）
 * @version 0.1
 * @date 2026-06-25
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include "video_encoder.h"

#include "mpp_buffer.h"
#include "rk_mpi.h"
#include "rk_type.h"

namespace remote_stream {

    class MppVideoEncoder : public VideoEncoder {
    public:
        MppVideoEncoder();
        ~MppVideoEncoder() override;

        int Init(int width, int height, int fps, int bitrate_bps,
                 int gop, PixelFormat format) override;
        void Deinit() override;
        int Encode(const uint8_t *yuv, size_t yuv_len,
                   int64_t pts_us, EncodedFrame &out) override;
        int SetBitrate(int bitrate_bps) override;
        int RequestIDR() override;

    private:
        MppCtx ctx_{nullptr};
        MppApi *mpi_{nullptr};
        MppBufferGroup buf_group_{nullptr};

        int width_{0};
        int height_{0};
        int stride_{0};
        int fps_{0};
        int bitrate_bps_{0};
        int gop_{0};
        int mpp_format_{MPP_FMT_YUV420SP_VU};

        bool inited_{false};
        int frame_count_{0};
    };

} // namespace remote_stream