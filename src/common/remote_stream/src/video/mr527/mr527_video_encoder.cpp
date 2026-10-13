/**
 * @file mr527_video_encoder.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief MR527 (Allwinner T527) H.264 编码器封装实现 —— cedar 硬件编码
 * @version 0.2
 * @date 2026-07-15
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 *
 * 走 Allwinner CedarC vencoder 库（libvencoder.so）。编码器入口库由
 * third_party/cedar/build_cedar_mr527.sh 从 tina_multimedia/libcedarc 源码交叉编译。
 *
 * 编码流程（参考 libcedarc/demo/vencoderDemo/EncoderTest.c 的 H264 路径）：
 *   VideoEncCreate(VENC_CODEC_H264)        // 内部已建 memops/ion/VE，无需上层介入
 *   -> VideoEncSetParameter(H264Param)      // profile/level/bitrate/fps/gop/RC
 *   -> VideoEncInit(VencBaseConfig)         // w/h/stride/eInputFormat；memops 由内部回填
 *   -> VideoEncGetParameter(H264SPSPPS)     // 取参数集缓存
 *   -> AllocInputBuffer                     // 分配 ion DMA 输入缓冲（编码器内置 FBM）
 *   每帧：
 *     GetOneAllocInputBuffer -> 紧凑 YUV 行行拷进 ion 缓冲(stride 感知)
 *     -> FlushCacheAllocInputBuffer -> AddOneInputBuffer -> VideoEncodeOneFrame
 *     -> AlreadyUsedInputBuffer/ReturnOneAllocInputBuffer
 *     -> GetOneBitstreamFrame -> 取码流(pData0[+pData1]) -> FreeOneBitStreamFrame
 *   -> VideoEncDestroy（内部调 VideoEncUnInit）
 */

#include "mr527_video_encoder.h"

#include <cstdlib>
#include <cstring>

#include "ld_log.h"

namespace remote_stream {

    namespace {

        // VE 要求 16 对齐。
        inline int Align16(int v) { return (v + 15) & ~15; }

        VENC_PIXEL_FMT PixelFormatToCedar(PixelFormat fmt) {
            switch (fmt) {
            case PIXEL_FMT_NV12:
                return VENC_PIXEL_YUV420SP; // UV 交织
            case PIXEL_FMT_NV21:
            default:
                return VENC_PIXEL_YVU420SP; // VU 交织（pipeline 硬编默认 NV21）
            }
        }

        // 码流是否已以 SPS NAL 开头（annex-B start code + nal_unit_type==7）。
        // 用于决定 IDR 帧是否需前插 SPS/PPS 参数集。
        bool StartsWithSps(const uint8_t *data, size_t len) {
            if (!data || len < 5) return false;
            // 跳过 00 00 00 01 或 00 00 01 起始码
            size_t off = 0;
            if (len >= 4 && data[0] == 0 && data[1] == 0 && data[2] == 0 && data[3] == 1) {
                off = 4;
            } else if (len >= 3 && data[0] == 0 && data[1] == 0 && data[2] == 1) {
                off = 3;
            } else {
                return false;
            }
            // nal_header = (forbidden_zero_bit<<7)|(nal_ref_idc<<5)|nal_unit_type；SPS type=7
            return (data[off] & 0x1F) == 7;
        }

    } // namespace

    Mr527VideoEncoder::Mr527VideoEncoder() = default;

    Mr527VideoEncoder::~Mr527VideoEncoder() { Deinit(); }

    int Mr527VideoEncoder::Init(int width, int height, int fps, int bitrate_bps,
                                int gop, PixelFormat format) {
        if (inited_) return 0;

        width_ = width;
        height_ = height;
        fps_ = (fps > 0) ? fps : 25;
        bitrate_bps_ = bitrate_bps;
        gop_ = gop;
        format_ = format;

        // 1) 创建编码器：VideoEncCreate 内部完成 GetVeOpsS/MemAdapterGetOpsS/ion open/
        //    CdcVeInit/EncAdapterInitializeMem，返回不透明句柄。
        enc_ = VideoEncCreate(VENC_CODEC_H264);
        if (!enc_) {
            LOGE("VideoEncCreate(VENC_CODEC_H264) 失败");
            return -1;
        }

        // 2) H264 编码参数。Constrained Baseline + level 3.1（与 x264 兜底版本一致，
        //    webrtc / H5 播放器兼容性最好；544×640≈1360 宏块 < level3.1 的 3600 上限）。
        VencH264Param hp;
        memset(&hp, 0, sizeof(hp));
        hp.sProfileLevel.nProfile = VENC_H264ProfileBaseline; // 66
        hp.sProfileLevel.nLevel = VENC_H264Level31;           // 31
        hp.bEntropyCodingCABAC = 0;                           // baseline 无 cabac
        hp.nFramerate = fps_;
        hp.nSrcFramerate = fps_;
        hp.nBitrate = bitrate_bps_;
        hp.nMaxKeyInterval = (gop_ > 0) ? gop_ : fps_; // 默认 1 秒一个 IDR
        hp.nCodingMode = VENC_FRAME_CODING;
        hp.sRcParam.eRcMode = AW_CBR; // 推流恒定码率（与 x264 ABR+VBV 行为对齐）
        if (VideoEncSetParameter(enc_, VENC_IndexParamH264Param, &hp) != 0) {
            LOGE("VideoEncSetParameter(H264Param) 失败");
            Deinit();
            return -2;
        }
        // 部分版本以这两个独立 index 为准，显式再设一次。
        int iv = bitrate_bps_;
        VideoEncSetParameter(enc_, VENC_IndexParamBitrate, &iv);
        iv = fps_;
        VideoEncSetParameter(enc_, VENC_IndexParamFramerate, &iv);
        iv = hp.nMaxKeyInterval;
        VideoEncSetParameter(enc_, VENC_IndexParamMaxKeyInterval, &iv);

        // 3) 基本配置：memops/veOpsS 由 VideoEncInit 内部从 enc_ 回填（见 vencoder.c）。
        int stride = Align16(width_);
        VencBaseConfig cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.nInputWidth = width_;
        cfg.nInputHeight = height_;
        cfg.nStride = stride;
        cfg.nDstWidth = width_;
        cfg.nDstHeight = height_;
        cfg.eInputFormat = PixelFormatToCedar(format_);
        cfg.bEncH264Nalu = 0; // 0=标准 annex-B；SPS/PPS 内联由下方前插逻辑兜底
        if (VideoEncInit(enc_, &cfg) != 0) {
            LOGE("VideoEncInit 失败");
            Deinit();
            return -3;
        }

        // 4) 取 SPS/PPS 参数集缓存（IDR 前插用）。
        VencHeaderData hdr;
        memset(&hdr, 0, sizeof(hdr));
        if (VideoEncGetParameter(enc_, VENC_IndexParamH264SPSPPS, &hdr) == 0 &&
            hdr.nLength > 0 && hdr.pBuffer) {
            sps_pps_ = static_cast<unsigned char *>(malloc(hdr.nLength));
            if (sps_pps_) {
                memcpy(sps_pps_, hdr.pBuffer, hdr.nLength);
                sps_pps_len_ = hdr.nLength;
            }
        }

        // 5) 分配 ion DMA 输入缓冲（编码器内置 FrameBufferManager 管理）。
        int align_h = Align16(height_);
        VencAllocateBufferParam bp;
        memset(&bp, 0, sizeof(bp));
        bp.nBufferNum = 1;
        bp.nSizeY = static_cast<unsigned int>(stride) * align_h;
        bp.nSizeC = bp.nSizeY / 2;
        if (AllocInputBuffer(enc_, &bp) != 0) {
            LOGE("AllocInputBuffer 失败");
            Deinit();
            return -4;
        }
        has_alloc_ = true;

        inited_ = true;
        LOGI("Mr527VideoEncoder(cedar) 初始化完成: %dx%d (stride=%d) @%dfps %dbps gop=%d",
             width_, height_, stride, fps_, bitrate_bps_, gop_);
        return 0;
    }

    void Mr527VideoEncoder::Deinit() {
        if (enc_) {
            if (has_alloc_) {
                ReleaseAllocInputBuffer(enc_);
                has_alloc_ = false;
            }
            VideoEncDestroy(enc_); // 内部调用 VideoEncUnInit
            enc_ = nullptr;
        }
        if (sps_pps_) {
            free(sps_pps_);
            sps_pps_ = nullptr;
            sps_pps_len_ = 0;
        }
        inited_ = false;
        frame_count_ = 0;
        request_idr_ = false;
    }

    int Mr527VideoEncoder::Encode(const uint8_t *yuv, size_t yuv_len,
                                  int64_t pts_us, EncodedFrame &out) {
        if (!inited_ || !yuv) return -1;

        // 紧凑布局校验：shm HALF 帧 = width*height*3/2（stride=width）。
        size_t expected = static_cast<size_t>(width_) * height_ * 3 / 2;
        if (yuv_len < expected) {
            LOGW("YUV 长度不足: %zu < %zu (期望 %dx%d*3/2)", yuv_len, expected, width_, height_);
            return -1;
        }

        // 取一块 ion 输入缓冲。
        VencInputBuffer ib;
        memset(&ib, 0, sizeof(ib));
        if (GetOneAllocInputBuffer(enc_, &ib) != 0) {
            LOGE("GetOneAllocInputBuffer 失败");
            return -2;
        }

        // 紧凑 YUV → ion 缓冲（行行拷，stride 感知；width 非 16 倍数时尾部留 pad）。
        // NV21/NV12 的 chroma 行步进 = stride（交织 2 字节/样，与 luma 同 stride）。
        int stride = Align16(width_);
        const uint8_t *src_y = yuv;
        const uint8_t *src_uv = yuv + static_cast<size_t>(width_) * height_;
        for (int i = 0; i < height_; ++i) {
            memcpy(ib.pAddrVirY + static_cast<size_t>(i) * stride, src_y + static_cast<size_t>(i) * width_, width_);
        }
        for (int i = 0; i < height_ / 2; ++i) {
            memcpy(ib.pAddrVirC + static_cast<size_t>(i) * stride, src_uv + static_cast<size_t>(i) * width_, width_);
        }
        ib.bEnableCorp = 0;
        FlushCacheAllocInputBuffer(enc_, &ib); // VE 经 DMA 读，需刷 cache

        ib.nPts = pts_us;

        // 强制 IDR：本次 VideoEncodeOneFrame 输出关键帧。
        if (request_idr_) {
            int one = 1;
            VideoEncSetParameter(enc_, VENC_IndexParamForceKeyFrame, &one);
            request_idr_ = false;
        }

        AddOneInputBuffer(enc_, &ib);
        int ret = VideoEncodeOneFrame(enc_);
        // 无论成功失败都归还输入缓冲（FBM 单缓冲，不还会卡死下一帧）。
        AlreadyUsedInputBuffer(enc_, &ib);
        ReturnOneAllocInputBuffer(enc_, &ib);
        if (ret < 0) {
            LOGE("VideoEncodeOneFrame 失败: %d", ret);
            return -3;
        }

        // 取码流（cedar 同步：一帧进一帧出）。
        VencOutputBuffer ob;
        memset(&ob, 0, sizeof(ob));
        if (GetOneBitstreamFrame(enc_, &ob) < 0) {
            LOGE("GetOneBitstreamFrame 失败");
            return -4;
        }

        out.data.clear();
        if (ob.nSize0 > 0 && ob.pData0) {
            out.data.insert(out.data.end(), ob.pData0, ob.pData0 + ob.nSize0);
        }
        if (ob.nSize1 > 0 && ob.pData1) { // 码流可能跨 pData0/pData1 两段
            out.data.insert(out.data.end(), ob.pData1, ob.pData1 + ob.nSize1);
        }
        bool is_key = (ob.nFlag & VENC_BUFFERFLAG_KEYFRAME) != 0;
        FreeOneBitStreamFrame(enc_, &ob);

        // IDR 前保证内联 SPS/PPS（cedar 默认行为因配置/版本而异；与 x264
        // b_repeat_headers=1 对齐，确保随机接入/重连可解）。
        if (is_key && sps_pps_ && sps_pps_len_ > 0 &&
            !StartsWithSps(out.data.data(), out.data.size())) {
            out.data.insert(out.data.begin(), sps_pps_, sps_pps_ + sps_pps_len_);
        }

        out.pts_us = pts_us;
        out.is_key_frame = is_key;

        static int enc_dbg = 0;
        int ec = enc_dbg++;
        if (ec < 5) {
            LOGI("[Encode#%d] cedar size=%zu key=%d flag=0x%x", ec, out.data.size(),
                 is_key ? 1 : 0, ob.nFlag);
        }

        frame_count_++;
        return 0;
    }

    int Mr527VideoEncoder::SetBitrate(int bitrate_bps) {
        if (!inited_ || bitrate_bps <= 0) return -1;
        int v = bitrate_bps;
        if (VideoEncSetParameter(enc_, VENC_IndexParamBitrate, &v) != 0) {
            LOGW("SetBitrate(VideoEncSetParameter) 失败");
            return -2;
        }
        bitrate_bps_ = bitrate_bps;
        LOGI("编码器码率更新为 %d bps", bitrate_bps_);
        return 0;
    }

    int Mr527VideoEncoder::RequestIDR() {
        if (!inited_) return -1;
        request_idr_ = true; // 下次 Encode 强制 IDR
        LOGI("已请求 IDR 关键帧");
        return 0;
    }

} // namespace remote_stream
