/**
 * @file cam_aligner.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 双摄对齐 + 差分门控融合（仅 PLATFORM_rk3576，依赖 OpenCV）。
 *        启动时用 ORB+RANSAC 标定 right→left homography（缓存），每帧把右路 warp 对齐到
 *        左路坐标系，逐像素差分门控：吻合处(地面/远景)按 0.5 均值融合去噪、偏移大处(近景)
 *        退回纯左路 → 消除近景重影/分裂。输出居中单幅（左路 640×544）。
 *        pImpl 藏 OpenCV 头，本文件不 include opencv，避免污染调用方。
 * @version 0.1
 * @date 2026-07-16
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <memory>

namespace remote_stream {

    class CamAligner {
    public:
        CamAligner();
        ~CamAligner();
        CamAligner(const CamAligner &) = delete;
        CamAligner &operator=(const CamAligner &) = delete;

        /// 喂一对 Y 平面（单通道 CV_8UC1，尺寸 w×h）做一次标定尝试。累计最多 kMaxAttempts 次。
        /// 返回 true 表示本次成功拿到可用 H（Ready() 随即变 true）。
        bool Calibrate(const uint8_t *left_y, const uint8_t *right_y, int w, int h);

        bool Ready() const;

        /// 标定尝试次数是否已耗尽（kMaxAttempts）。Ready()==false 且 Exhausted()==true → 放弃，回落。
        bool Exhausted() const;

        /// 重置（清 H、重新开始标定）。
        void Reset();

        /// 融合一帧：left/right 为完整 NV21（Y + UV），out 输出 NV21（同尺寸）。
        /// 右路 Y 经 H warp 对齐 → 与左路 Y 差分门控合成；UV 取左路。thresh=差分门限。
        /// 未 Ready 时直接拷贝左路（安全回落）。
        void WarpBlend(const uint8_t *left_nv21, const uint8_t *right_nv21,
                       uint8_t *out_nv21, int w, int h, int thresh);

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };

} // namespace remote_stream
