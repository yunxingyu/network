/**
 * @file mr527_video_encoder.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief MR527 (Allwinner T527) H.264 视频编码器封装
 * @version 0.2
 * @date 2026-07-15
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 *
 * 编码后端二选一，由 CMake 选项 MR527_USE_CEDAR_ENCODER 控制（默认 ON）：
 *
 * - **cedar 硬件编码（默认，MR527_USE_CEDAR_ENCODER=ON）**：经 /dev/cedar_dev 的 legacy
 *   ion API，由 CedarC 用户态库 libvencoder.so 驱动（VideoEncCreate → Init → Encode →
 *   Destroy）。SDK 头 + 四个入口库（libvencoder/libcdc_base/libMemAdapter/libvenc_base）
 *   由 third_party/cedar/build_cedar_mr527.sh 从 tina_multimedia/libcedarc 源码用 mr527
 *   工具链交叉编译产出；codec 插件（libvenc_h264 等）取树内预编。输入 YUV 经 ion DMA
 *   缓冲，硬件 VE 编码，CPU 占用远低于软编。
 *
 * - **x264 软件编码（兜底，MR527_USE_CEDAR_ENCODER=OFF）**：ultrafast + zerolatency，
 *   Constrained Baseline，NV21 原生。cedar 在某台设备/固件上不可用时翻开关重编即可，
 *   类名 / 接入点 / factory 均不变。
 *
 * 类名 Mr527VideoEncoder 与 factory 不随后端变化；本头按 USE_CEDAR_ENCODER 宏分别
 * 暴露两组私有成员，对应 mr527_video_encoder.cpp（cedar）/ mr527_video_encoder_x264.cpp
 * （x264）两个实现，CMake 只编译其一。
 */

#pragma once

#include <cstdint>

#include "video_encoder.h"

#ifdef USE_CEDAR_ENCODER
extern "C" {
#include "memoryAdapter.h"
#include "vencoder.h"
}
#else
#include <x264.h>
#endif

namespace remote_stream {

    class Mr527VideoEncoder : public VideoEncoder {
    public:
        Mr527VideoEncoder();
        ~Mr527VideoEncoder() override;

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
        PixelFormat format_{PIXEL_FMT_NV21};
        int64_t frame_count_{0};

#ifdef USE_CEDAR_ENCODER
        // cedar 句柄：全局 typedef ::VideoEncoder == void*；:: 限定以避开与本命名空间
        // 基类 VideoEncoder 同名。cedar C 接口形参类型在头文件处已解析为全局 typedef，
        // 故直接传 enc_ 即可，无需 cast。
        ::VideoEncoder *enc_{nullptr};
        bool has_alloc_{false}; // AllocInputBuffer 已成功（Deinit 时需 Release）
        // SPS/PPS 参数集缓存：cedar 默认未必每个 IDR 前都内联，传输层/解码器需参数集，
        // 故取一次缓存，IDR 帧若码流未自带则前插（与 x264 b_repeat_headers=1 行为对齐）。
        unsigned char *sps_pps_{nullptr};
        unsigned int sps_pps_len_{0};
        bool request_idr_{false}; // RequestIDR 置位，下次 Encode 强制 IDR
#else
        x264_t *encoder_{nullptr};
        x264_param_t param_{};
        x264_picture_t pic_{};
        bool request_idr_{false}; // RequestIDR 置位，下次 Encode 强制 IDR
#endif
    };

} // namespace remote_stream
