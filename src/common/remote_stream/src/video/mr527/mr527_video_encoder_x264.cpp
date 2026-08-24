/**
 * @file mr527_video_encoder.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief MR527 (Allwinner T527) H.264 视频编码器封装实现（x264 软编兜底）
 * @version 0.1
 * @date 2026-06-26
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 *
 * 以 x264 软件编码兜底，待 cedar 硬件编码 SDK 集成后替换（见头文件与
 * docs/mr527_encoder_research.md）。
 */

#include "mr527_video_encoder.h"

#include <cstring>

#include "ld_log.h"

namespace remote_stream {

    namespace {

        int PixelFormatToX264(PixelFormat fmt) {
            switch (fmt) {
            case PIXEL_FMT_NV21:
                return X264_CSP_NV21;
            case PIXEL_FMT_NV12:
                return X264_CSP_NV12;
            default:
                return X264_CSP_NV21;
            }
        }

    } // namespace

    Mr527VideoEncoder::Mr527VideoEncoder() = default;

    Mr527VideoEncoder::~Mr527VideoEncoder() {
        Deinit();
    }

    int Mr527VideoEncoder::Init(int width, int height, int fps, int bitrate_bps,
                                int gop, PixelFormat format) {
        if (inited_) {
            return 0;
        }

        width_ = width;
        height_ = height;
        fps_ = (fps > 0) ? fps : 25;
        bitrate_bps_ = bitrate_bps;
        gop_ = gop;
        format_ = format;

        if (x264_param_default_preset(&param_, "ultrafast", "zerolatency") < 0) {
            LOGE("x264_param_default_preset 失败");
            return -1;
        }

        param_.i_width = width_;
        param_.i_height = height_;
        param_.i_csp = PixelFormatToX264(format_);
        param_.i_fps_num = fps_;
        param_.i_fps_den = 1;
        param_.i_keyint_max = (gop_ > 0) ? gop_ : fps_; // 默认 1 秒一个 IDR
        // 用递增帧号做 x264 内部时间戳（timebase = 1/fps），避免 shm pts 抖动影响
        // VBV；真实 pts_us 在 Encode 中回传给传输层，两者分离。
        param_.i_timebase_num = 1;
        param_.i_timebase_den = fps_;

        param_.rc.i_rc_method = X264_RC_ABR;       // x264 无 CBR，用 ABR + 下述 VBV 逼近恒定码率
        param_.rc.i_bitrate = bitrate_bps_ / 1000; // x264 用 kbps
        param_.rc.i_vbv_max_bitrate = bitrate_bps_ / 1000;
        param_.rc.i_vbv_buffer_size = bitrate_bps_ / 1000;

        // Constrained Baseline：无 B 帧 / 无 cabac，webrtc / H5 播放器兼容性最好
        // （ultrafast 已关这些工具，apply 不会冲突）。
        if (x264_param_apply_profile(&param_, "baseline") < 0) {
            LOGE("x264_param_apply_profile(baseline) 失败");
            return -2;
        }
        param_.b_repeat_headers = 1; // 每个 IDR 前插 SPS/PPS，便于随机接入 / 重连

        encoder_ = x264_encoder_open(&param_);
        if (!encoder_) {
            LOGE("x264_encoder_open 失败");
            return -3;
        }

        x264_picture_init(&pic_);
        pic_.img.i_csp = param_.i_csp;
        pic_.img.i_plane = 2;
        pic_.img.i_stride[0] = width_; // Y plane
        pic_.img.i_stride[1] = width_; // NV21/NV12 UV interleaved，stride = width

        inited_ = true;
        LOGI("Mr527VideoEncoder(x264) 初始化完成: %dx%d @%dfps %dbps gop=%d",
             width_, height_, fps_, bitrate_bps_, gop_);
        return 0;
    }

    void Mr527VideoEncoder::Deinit() {
        if (encoder_) {
            x264_encoder_close(encoder_);
            encoder_ = nullptr;
        }
        inited_ = false;
        frame_count_ = 0;
        request_idr_ = false;
    }

    int Mr527VideoEncoder::Encode(const uint8_t *yuv, size_t yuv_len,
                                  int64_t pts_us, EncodedFrame &out) {
        if (!inited_ || !yuv) {
            return -1;
        }

        // shm HALF 帧为紧凑布局（width*height*3/2，stride=width），见 shm_video_source.cpp
        size_t expected = static_cast<size_t>(width_) * height_ * 3 / 2;
        if (yuv_len < expected) {
            LOGW("YUV 长度不足: %zu < %zu (期望 %dx%d*3/2)", yuv_len, expected, width_, height_);
            return -1;
        }

        // 紧凑布局：plane[0]=Y，plane[1]=UV 交织（NV21: VU；NV12: UV）
        pic_.img.plane[0] = const_cast<uint8_t *>(yuv);
        pic_.img.plane[1] = const_cast<uint8_t *>(yuv) + static_cast<size_t>(width_) * height_;

        pic_.i_pts = frame_count_++;
        bool want_idr = request_idr_; // 记录是否请求强制 IDR
        pic_.i_type = want_idr ? X264_TYPE_IDR : X264_TYPE_AUTO;
        request_idr_ = false;

        static int enc_dbg = 0;
        int ec = enc_dbg++;
        if (ec < 5) {
            LOGI("[Encode#%d] before x264 pts=%lld csp=%d s0=%d s1=%d p0=%p p1=%p",
                 ec, static_cast<long long>(pic_.i_pts), pic_.img.i_csp,
                 pic_.img.i_stride[0], pic_.img.i_stride[1], pic_.img.plane[0],
                 pic_.img.plane[1]);
        }
        x264_nal_t *nals = nullptr;
        int i_nals = 0;
        // pic_in / pic_out 必须分离：复用同一对象时，x264 编码结束写回 pic_out
        // (i_type / b_keyframe) 会污染输入字段，导致强制 IDR(X264_TYPE_IDR) 与
        // b_keyframe 误判失效——曾表现为 p2p 推流首帧后持续花屏、PLI 后仍不出 IDR。
        x264_picture_t pic_out;
        x264_picture_init(&pic_out);
        int n = x264_encoder_encode(encoder_, &nals, &i_nals, &pic_, &pic_out);
        if (ec < 5) LOGI("[Encode#%d] after x264 n=%d", ec, n);
        if (n < 0) {
            LOGE("x264_encoder_encode 失败: %d", n);
            return -2;
        }

        // ultrafast + zerolatency：每帧同步输出。x264_encoder_encode 返回值 n 是编码
        // 字节数(i_frame_size)，*pi_nal(i_nals)才是 NAL 个数。遍历 NAL 必须用 i_nals：
        // 误用 n（首帧 IDR 字节数可达 ~25KB）会让 nals[i] 远超实际 NAL 数 → 越界 SIGSEGV。
        out.data.clear();
        bool has_idr_nal = false;
        for (int i = 0; i < i_nals; i++) {
            out.data.insert(out.data.end(), nals[i].p_payload,
                            nals[i].p_payload + nals[i].i_payload);
            if (nals[i].i_type == 5 /* NAL_SLICE_IDR */) has_idr_nal = true;
        }

        out.pts_us = pts_us; // 回传真实时间戳给传输层（与 x264 内部 i_pts 分离）
        // 直接看码流里是否含 IDR NAL(type=5)，比 b_keyframe 字段更可靠
        out.is_key_frame = has_idr_nal || (pic_out.b_keyframe != 0);

        return 0;
    }

    int Mr527VideoEncoder::SetBitrate(int bitrate_bps) {
        if (!inited_ || bitrate_bps <= 0) {
            return -1;
        }

        x264_encoder_parameters(encoder_, &param_); // void 返回，取当前编码器参数
        param_.rc.i_bitrate = bitrate_bps / 1000;
        param_.rc.i_vbv_max_bitrate = bitrate_bps / 1000;
        param_.rc.i_vbv_buffer_size = bitrate_bps / 1000;
        bitrate_bps_ = bitrate_bps;

        if (x264_encoder_reconfig(encoder_, &param_) < 0) {
            LOGW("x264_encoder_reconfig 失败");
            return -3;
        }
        LOGI("编码器码率更新为 %d bps", bitrate_bps_);
        return 0;
    }

    int Mr527VideoEncoder::RequestIDR() {
        if (!inited_) {
            return -1;
        }
        request_idr_ = true;
        LOGI("已请求 IDR 关键帧");
        return 0;
    }

} // namespace remote_stream
