/**
 * @file mpp_video_encoder.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief Rockchip MPP 硬件 H.264 视频编码器封装实现（RK3576 平台）
 * @version 0.1
 * @date 2026-06-25
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "mpp_video_encoder.h"

#include <cstring>
#include <stdio.h>

#include "ld_log.h"
#include "mpp_buffer.h"
#include "mpp_frame.h"
#include "mpp_meta.h"
#include "mpp_packet.h"
#include "rk_venc_cfg.h"
#include "rk_venc_rc.h"

namespace remote_stream {

    namespace {

        inline int Align16(int v) {
            return (v + 15) & ~15;
        }

        int PixelFormatToMpp(PixelFormat fmt) {
            switch (fmt) {
            case PIXEL_FMT_NV21:
                return MPP_FMT_YUV420SP_VU;
            case PIXEL_FMT_NV12:
                return MPP_FMT_YUV420SP;
            default:
                return MPP_FMT_YUV420SP_VU;
            }
        }

    } // namespace

    MppVideoEncoder::MppVideoEncoder() = default;

    MppVideoEncoder::~MppVideoEncoder() {
        Deinit();
    }

    int MppVideoEncoder::Init(int width, int height, int fps, int bitrate_bps,
                              int gop, PixelFormat format) {
        if (inited_) {
            return 0;
        }

        width_ = width;
        height_ = height;
        stride_ = Align16(width);
        fps_ = fps;
        bitrate_bps_ = bitrate_bps;
        gop_ = gop;
        mpp_format_ = PixelFormatToMpp(format);

        MPP_RET ret = mpp_create(&ctx_, &mpi_);
        if (ret != MPP_OK || !ctx_ || !mpi_) {
            LOGE("mpp_create 失败: %d", ret);
            return -1;
        }

        ret = mpp_init(ctx_, MPP_CTX_ENC, MPP_VIDEO_CodingAVC);
        if (ret != MPP_OK) {
            LOGE("mpp_init 失败: %d", ret);
            Deinit();
            return -2;
        }

        MppEncCfg cfg = nullptr;
        ret = mpp_enc_cfg_init(&cfg);
        if (ret != MPP_OK) {
            LOGE("mpp_enc_cfg_init 失败: %d", ret);
            Deinit();
            return -3;
        }

        mpp_enc_cfg_set_s32(cfg, "prep:width", width_);
        mpp_enc_cfg_set_s32(cfg, "prep:height", height_);
        mpp_enc_cfg_set_s32(cfg, "prep:hor_stride", stride_);
        mpp_enc_cfg_set_s32(cfg, "prep:ver_stride", height_);
        mpp_enc_cfg_set_s32(cfg, "prep:format", mpp_format_);

        mpp_enc_cfg_set_s32(cfg, "rc:mode", MPP_ENC_RC_MODE_CBR);
        mpp_enc_cfg_set_s32(cfg, "rc:bps_target", bitrate_bps_);
        mpp_enc_cfg_set_s32(cfg, "rc:bps_max", bitrate_bps_ * 6 / 5);
        mpp_enc_cfg_set_s32(cfg, "rc:bps_min", bitrate_bps_ * 4 / 5);
        mpp_enc_cfg_set_s32(cfg, "rc:fps_in_num", fps_);
        mpp_enc_cfg_set_s32(cfg, "rc:fps_in_denorm", 1);
        mpp_enc_cfg_set_s32(cfg, "rc:fps_out_num", fps_);
        mpp_enc_cfg_set_s32(cfg, "rc:fps_out_denorm", 1);
        mpp_enc_cfg_set_s32(cfg, "rc:gop", gop_);

        mpp_enc_cfg_set_s32(cfg, "codec:type", MPP_VIDEO_CodingAVC);
        // 对齐 KVS WebRTC 只注册/协商的 Constrained Baseline 42E01F（RTC_CODEC_H264_PROFILE_
        // 42E01F_LEVEL_ASYMMETRY_ALLOWED_PACKETIZATION_MODE）：原先 High(100) 与 SDP 不一致，
        // 部分硬解端可能拒解。Baseline(66) 不支持 CABAC/8x8 transform，一并关闭（4Mbps 下画质差异可忽略）。
        mpp_enc_cfg_set_s32(cfg, "h264:profile", 66);
        // 544×640 ≈ 1360 宏块，H.264 level 3.1（3600 宏块上限）足够（仅推 HALF；ORIGIN 采集已注释）
        mpp_enc_cfg_set_s32(cfg, "h264:level", 31);
        mpp_enc_cfg_set_s32(cfg, "h264:stream_type", 0);
        mpp_enc_cfg_set_s32(cfg, "h264:cabac_en", 0);
        mpp_enc_cfg_set_s32(cfg, "h264:trans8x8", 0);

        ret = mpi_->control(ctx_, MPP_ENC_SET_CFG, cfg);
        mpp_enc_cfg_deinit(cfg);
        if (ret != MPP_OK) {
            LOGE("MPP_ENC_SET_CFG 失败: %d", ret);
            Deinit();
            return -4;
        }

        ret = mpp_buffer_group_get_internal(&buf_group_, MPP_BUFFER_TYPE_DRM);
        if (ret != MPP_OK || !buf_group_) {
            LOGE("mpp_buffer_group_get_internal 失败: %d", ret);
            Deinit();
            return -5;
        }

        inited_ = true;
        LOGI("MppVideoEncoder 初始化完成: %dx%d (stride=%d) @%dfps %dbps gop=%d",
             width_, height_, stride_, fps_, bitrate_bps_, gop_);
        return 0;
    }

    void MppVideoEncoder::Deinit() {
        if (buf_group_) {
            mpp_buffer_group_put(buf_group_);
            buf_group_ = nullptr;
        }
        if (ctx_) {
            mpp_destroy(ctx_);
            ctx_ = nullptr;
        }
        mpi_ = nullptr;
        inited_ = false;
        frame_count_ = 0;
    }

    int MppVideoEncoder::Encode(const uint8_t *yuv, size_t yuv_len,
                                int64_t pts_us, EncodedFrame &out) {
        if (!inited_ || !yuv || yuv_len == 0) {
            return -1;
        }

        size_t expected = static_cast<size_t>(stride_) * height_ * 3 / 2;
        size_t copy_len = yuv_len < expected ? yuv_len : expected;
        size_t buf_size = expected;

        MppBuffer buffer = nullptr;
        MPP_RET ret = mpp_buffer_get(buf_group_, &buffer, buf_size);
        if (ret != MPP_OK || !buffer) {
            LOGE("mpp_buffer_get 失败: %d", ret);
            return -2;
        }
        memcpy(mpp_buffer_get_ptr(buffer), yuv, copy_len);

        MppFrame frame = nullptr;
        ret = mpp_frame_init(&frame);
        if (ret != MPP_OK || !frame) {
            LOGE("mpp_frame_init 失败: %d", ret);
            mpp_buffer_put(buffer);
            return -3;
        }

        mpp_frame_set_width(frame, width_);
        mpp_frame_set_height(frame, height_);
        mpp_frame_set_hor_stride(frame, stride_);
        mpp_frame_set_ver_stride(frame, height_);
        mpp_frame_set_fmt(frame, static_cast<MppFrameFormat>(mpp_format_));
        mpp_frame_set_pts(frame, pts_us);
        mpp_frame_set_buffer(frame, buffer);

        ret = mpi_->encode_put_frame(ctx_, frame);
        mpp_frame_deinit(&frame);
        mpp_buffer_put(buffer);
        if (ret != MPP_OK) {
            LOGE("encode_put_frame 失败: %d", ret);
            return -4;
        }

        MppPacket packet = nullptr;
        ret = mpi_->encode_get_packet(ctx_, &packet);
        if (ret != MPP_OK) {
            LOGE("encode_get_packet 失败: %d", ret);
            return -5;
        }

        if (!packet) {
            return 0;
        }

        void *data = mpp_packet_get_data(packet);
        size_t len = mpp_packet_get_length(packet);
        if (data && len > 0) {
            out.data.assign(static_cast<uint8_t *>(data), static_cast<uint8_t *>(data) + len);
        }
        out.pts_us = pts_us;

        MppMeta meta = mpp_packet_get_meta(packet);
        RK_S32 is_intra = 0;
        if (meta) {
            mpp_meta_get_s32_d(meta, KEY_OUTPUT_INTRA, &is_intra, 0);
        }
        out.is_key_frame = (is_intra != 0);

        mpp_packet_deinit(&packet);
        frame_count_++;
        return 0;
    }

    int MppVideoEncoder::SetBitrate(int bitrate_bps) {
        if (!inited_ || bitrate_bps <= 0) {
            return -1;
        }

        bitrate_bps_ = bitrate_bps;
        MppEncCfg cfg = nullptr;
        MPP_RET ret = mpp_enc_cfg_init(&cfg);
        if (ret != MPP_OK) {
            return -2;
        }

        mpp_enc_cfg_set_s32(cfg, "rc:mode", MPP_ENC_RC_MODE_CBR);
        mpp_enc_cfg_set_s32(cfg, "rc:bps_target", bitrate_bps_);
        mpp_enc_cfg_set_s32(cfg, "rc:bps_max", bitrate_bps_ * 6 / 5);
        mpp_enc_cfg_set_s32(cfg, "rc:bps_min", bitrate_bps_ * 4 / 5);

        ret = mpi_->control(ctx_, MPP_ENC_SET_CFG, cfg);
        mpp_enc_cfg_deinit(cfg);

        if (ret != MPP_OK) {
            LOGW("SetBitrate 失败: %d", ret);
            return -3;
        }
        LOGI("编码器码率更新为 %d bps", bitrate_bps_);
        return 0;
    }

    int MppVideoEncoder::RequestIDR() {
        if (!inited_) {
            return -1;
        }
        RK_S32 need_idr = 1;
        MPP_RET ret = mpi_->control(ctx_, MPP_ENC_SET_IDR_FRAME, &need_idr);
        if (ret != MPP_OK) {
            LOGW("RequestIDR 失败: %d", ret);
            return -2;
        }
        LOGI("已请求 IDR 关键帧");
        return 0;
    }

} // namespace remote_stream