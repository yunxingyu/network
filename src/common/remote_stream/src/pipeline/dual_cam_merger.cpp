/**
 * @file dual_cam_merger.cpp
 * @brief 双摄合并实现：L1 重叠交叉淡入 + L2 差分门控融合。
 */

#include "pipeline/dual_cam_merger.h"

#include <algorithm>
#include <cstring>

#include "ld_log.h"

#ifdef RS_DUAL_CAM_PLATFORM
#include "cam_aligner.h" // L2 差分门控融合（OpenCV），rk3576/mr527
#endif

namespace remote_stream {

    DualCamMerger::DualCamMerger() = default;

    DualCamMerger::~DualCamMerger() {
#ifdef RS_DUAL_CAM_PLATFORM
        aligner_.reset();
#endif
    }

    void DualCamMerger::SetParams(const MergeParams &p) {
        params_ = p;
#ifdef RS_DUAL_CAM_PLATFORM
        if (params_.align_enable) {
            aligner_ = std::make_unique<CamAligner>();
        }
        align_state_ = L2State::COLLECTING;
#endif
    }

    int DualCamMerger::Merge(const uint8_t *left, const uint8_t *right,
                             VideoFrame &out, uint64_t ts_us) {
        const int rw = params_.rot_w;
        const int rh = params_.rot_h;
        const size_t nv21 = static_cast<size_t>(rw) * rh * 3 / 2;

        // 确保左右缓冲
        if (left_buf_.size() < nv21) left_buf_.resize(nv21);
        if (right_buf_.size() < nv21) right_buf_.resize(nv21);
        std::memcpy(left_buf_.data(), left, nv21);
        std::memcpy(right_buf_.data(), right, nv21);

#ifdef RS_DUAL_CAM_PLATFORM
        // ── L2 差分门控融合 ──
        if (params_.align_enable && aligner_) {
            if (merge_buf_.size() < nv21) merge_buf_.resize(nv21);

            if (align_state_ == L2State::COLLECTING) {
                aligner_->Calibrate(left_buf_.data(), right_buf_.data(), rw, rh);
                if (aligner_->Ready()) {
                    align_state_ = L2State::READY;
                    LOGI("[L2] CamAligner 标定完成，进入差分门控融合");
                } else if (aligner_->Exhausted()) {
                    align_state_ = L2State::FAILED;
                    LOGW("[L2] CamAligner 标定失败，回落纯左路");
                }
            }
            if (align_state_ == L2State::READY) {
                aligner_->WarpBlend(left_buf_.data(), right_buf_.data(),
                                    merge_buf_.data(), rw, rh, params_.align_thresh);
            } else {
                std::memcpy(merge_buf_.data(), left_buf_.data(), nv21);
            }
            out.data = merge_buf_.data();
            out.len = nv21;
            out.width = rw;
            out.height = rh;
            out.timestamp_us = ts_us;
            return 0;
        }
#endif

        // ── L1 重叠交叉淡入 ──
        int overlap = params_.overlap_px;
        if (overlap < 0) overlap = 0;
        if (overlap >= rw) overlap = rw;
        overlap = (overlap + 15) & ~15;
        const int pano_w = rw * 2 - overlap;
        const int left_end = rw - overlap;
        const size_t y_plane = static_cast<size_t>(rw) * rh;
        const size_t uv_rows = static_cast<size_t>(rh) / 2;
        const size_t merge_y = static_cast<size_t>(pano_w) * rh;
        const size_t merge_total = merge_y + static_cast<size_t>(pano_w) * uv_rows;
        if (merge_buf_.size() < merge_total) merge_buf_.resize(merge_total);

        uint8_t *md = merge_buf_.data();
        const uint8_t *r0 = left_buf_.data();
        const uint8_t *r1 = right_buf_.data();
        const int vshift = params_.vshift_px;

        auto luma_ry = [rh, vshift](int y) -> int {
            int ry = y - vshift;
            if (ry < 0) ry = 0;
            if (ry >= rh) ry = rh - 1;
            return ry;
        };

        // Y 平面拼接
        for (int y = 0; y < rh; ++y) {
            uint8_t *drow = md + static_cast<size_t>(y) * pano_w;
            const uint8_t *lrow = r0 + static_cast<size_t>(y) * rw;
            const uint8_t *rrow = r1 + static_cast<size_t>(luma_ry(y)) * rw;
            if (left_end > 0) memcpy(drow, lrow, left_end);
            if (overlap > 0) {
                for (int ci = 0; ci < overlap; ++ci) {
                    int l = lrow[left_end + ci];
                    int rr = rrow[ci];
                    drow[left_end + ci] = static_cast<uint8_t>(
                        (l * (overlap - ci) + rr * ci) / overlap);
                }
            }
            if (left_end > 0) memcpy(drow + rw, rrow + overlap, left_end);
        }

        // 色度平面拼接（半高）
        const int uv_h = static_cast<int>(uv_rows);
        const int vshift_c = vshift / 2;
        for (int y = 0; y < uv_h; ++y) {
            uint8_t *drow = md + merge_y + static_cast<size_t>(y) * pano_w;
            const uint8_t *lrow = r0 + y_plane + static_cast<size_t>(y) * rw;
            int cry = y - vshift_c;
            if (cry < 0) cry = 0;
            if (cry >= uv_h) cry = uv_h - 1;
            const uint8_t *rrow = r1 + y_plane + static_cast<size_t>(cry) * rw;
            if (left_end > 0) memcpy(drow, lrow, left_end);
            if (overlap > 0) {
                for (int ci = 0; ci < overlap; ++ci) {
                    int l = lrow[left_end + ci];
                    int rr = rrow[ci];
                    drow[left_end + ci] = static_cast<uint8_t>(
                        (l * (overlap - ci) + rr * ci) / overlap);
                }
            }
            if (left_end > 0) memcpy(drow + rw, rrow + overlap, left_end);
        }

        out.data = md;
        out.len = merge_total;
        out.width = pano_w;
        out.height = rh;
        out.timestamp_us = ts_us;
        return 0;
    }

} // namespace remote_stream
