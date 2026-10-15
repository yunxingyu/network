/**
 * @file dual_cam_merger.h
 * @brief 双摄合并器：L1 重叠交叉淡入 + L2 差分门控融合（CamAligner）。
 *        从 ShmVideoSource 拆分（R14）。
 */

#pragma once

#include <cstdint>
#include <memory>
#include <stddef.h>
#include <vector>

#include "video_source.h"

namespace remote_stream {
#ifdef RS_DUAL_CAM_PLATFORM
    class CamAligner; // L2 差分门控融合（cam_aligner.h），pImpl 藏 OpenCV
#endif

    /// 双摄合并参数
    struct MergeParams {
        bool enable{false};
        int overlap_px{0};        // L1 重叠宽（旋转后坐标系，已向上取整到 16 的倍数）
        int vshift_px{0};         // 右路相对左路垂直偏移（+向下）
        bool align_enable{false}; // L2 差分门控融合（需 merge_enable）
        int align_thresh{30};     // L2 差分门限
        int rot_w{640};           // 旋转后宽
        int rot_h{544};           // 旋转后高
    };

    /// 双摄合并器
    class DualCamMerger {
    public:
        DualCamMerger();
        ~DualCamMerger();

        /// 设置合并参数
        void SetParams(const MergeParams &p);

        /// 合并左右两路已旋转帧 → 单帧输出
        /// @param left      左路 NV21（已旋转到 640×544）
        /// @param right     右路 NV21（已旋转到 640×544）
        /// @param out       输出帧（data 指向内部缓冲区）
        /// @param ts_us     原始帧时间戳
        /// @return 0 成功，负数失败（回落单路）
        int Merge(const uint8_t *left, const uint8_t *right,
                  VideoFrame &out, uint64_t ts_us);

    private:
        MergeParams params_;
        std::vector<uint8_t> left_buf_;
        std::vector<uint8_t> right_buf_;
        std::vector<uint8_t> merge_buf_;

#ifdef RS_DUAL_CAM_PLATFORM
        std::unique_ptr<CamAligner> aligner_;
        enum class L2State { COLLECTING,
                             READY,
                             FAILED } align_state_{L2State::COLLECTING};
#endif
    };

} // namespace remote_stream
