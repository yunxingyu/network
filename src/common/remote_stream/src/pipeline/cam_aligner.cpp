/**
 * @file cam_aligner.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 双摄对齐 + 差分门控融合实现（OpenCV）。rk3576 / mr527 编译（host 不编）。
 * @version 0.1
 * @date 2026-07-16
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#if defined(PLATFORM_rk3576) || defined(PLATFORM_mr527)

#include "cam_aligner.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include <opencv2/calib3d.hpp>
#include <opencv2/core.hpp>
#include <opencv2/features2d.hpp>
#include <opencv2/imgproc.hpp>

#if defined(PLATFORM_rk3576)
#include "im2d.h" // RGA im2d: wrapbuffer_virtualaddr / imresize / imcheck（Y 平面硬件缩放）
#endif

#include "ld_log.h"

namespace remote_stream {

    namespace {
        constexpr int kMaxAttempts = 15;  // 最多喂 15 帧尝试标定
        constexpr int kMinInliers = 20;   // RANSAC 最少内点数
        constexpr int kMinKeypoints = 8;  // 最少特征点
        constexpr int kBrightGuard = 200; // 亮度自适应分界：>128 减半权重，>192 再减半

        // 半分辨率缩放（L2 性能优化：warp 在半分辨率做，像素 1/4）。
        // rk3576：RGA 硬件缩放单通道 Y（RK_FORMAT_YCbCr_400），免费、不占 CPU。
        // mr527：无 RGA，退 cv::resize（CPU，开销小）。
        bool ResizeY(const uint8_t *src, int sw, int sh,
                     uint8_t *dst, int dw, int dh) {
#if defined(PLATFORM_rk3576)
            rga_buffer_t s = wrapbuffer_virtualaddr(const_cast<uint8_t *>(src), sw, sh,
                                                    RK_FORMAT_YCbCr_400);
            rga_buffer_t d = wrapbuffer_virtualaddr(dst, dw, dh, RK_FORMAT_YCbCr_400);
            im_rect rs{}, rd{};
            if (imcheck(s, d, rs, rd) != IM_STATUS_NOERROR) return false;
            return imresize(s, d) == IM_STATUS_SUCCESS; // fx=fy=0 → 用 dst 尺寸
#else
            cv::Mat s(sh, sw, CV_8UC1, const_cast<uint8_t *>(src));
            cv::Mat d(dh, dw, CV_8UC1, dst);
            cv::resize(s, d, cv::Size(dw, dh));
            return !d.empty();
#endif
        }
    } // namespace

    struct CamAligner::Impl {
        cv::Mat H;           // right→left homography 全分辨率（3×3 CV_64F），空=未标定
        cv::Mat D;           // 半分辨率等价矩阵 = S·H·Z（半分辨率 warp 用），空=未算
        cv::Mat right_half;  // 右路 Y 缩到半分辨率（如 320×272）
        cv::Mat warped_half; // 半分辨率 warp 输出（320×272）
        cv::Mat warped_full; // 放大回全分辨率的 warped（640×544，喂给 blend）
        cv::Mat out_y;       // 合成结果 Y（640×544）
        bool ready{false};
        bool use_half{true}; // RGA 半分辨率缩放可用（首次失败则永久回退全分辨率 warp）
        int attempts{0};
        uint8_t weight_lut[256]{}; // 差分权重 LUT，避免实时整数除法
        int last_thresh{-1};       // 上次 LUT 对应的 thresh，变化时重建
    };

    CamAligner::CamAligner() : impl_(std::make_unique<Impl>()) {}
    CamAligner::~CamAligner() = default;
    bool CamAligner::Ready() const { return impl_->ready; }
    bool CamAligner::Exhausted() const { return impl_->attempts >= kMaxAttempts; }

    void CamAligner::Reset() {
        impl_->ready = false;
        impl_->attempts = 0;
        impl_->H = cv::Mat();
        impl_->D = cv::Mat();
        impl_->use_half = false;
        impl_->last_thresh = -1; // 强制下次重建 LUT
        impl_->warped_full = cv::Mat();
        impl_->out_y = cv::Mat();
        impl_->right_half = cv::Mat();
        impl_->warped_half = cv::Mat();
    }

    bool CamAligner::Calibrate(const uint8_t *left_y, const uint8_t *right_y,
                               int w, int h) {
        if (impl_->ready) return true;
        if (impl_->attempts >= kMaxAttempts) return false;
        impl_->attempts++;

        // 非 owning wrap：共享内存里的 Y 平面直接喂 OpenCV，不拷贝。
        cv::Mat L(h, w, CV_8UC1, const_cast<uint8_t *>(left_y));
        cv::Mat R(h, w, CV_8UC1, const_cast<uint8_t *>(right_y));

        auto orb = cv::ORB::create(1000);
        std::vector<cv::KeyPoint> kp_l, kp_r;
        cv::Mat des_l, des_r;
        orb->detectAndCompute(L, cv::noArray(), kp_l, des_l);
        orb->detectAndCompute(R, cv::noArray(), kp_r, des_r);
        if (des_l.empty() || des_r.empty() ||
            kp_l.size() < static_cast<size_t>(kMinKeypoints) ||
            kp_r.size() < static_cast<size_t>(kMinKeypoints)) {
            LOGW("[CamAligner] 特征点不足(左%zu 右%zu) attempt=%d/%d",
                 kp_l.size(), kp_r.size(), impl_->attempts, kMaxAttempts);
            return false;
        }

        cv::BFMatcher matcher(cv::NORM_HAMMING);
        std::vector<cv::DMatch> matches;
        matcher.match(des_l, des_r, matches);
        if (matches.size() < static_cast<size_t>(kMinKeypoints)) {
            LOGW("[CamAligner] 匹配不足(%zu) attempt=%d/%d", matches.size(),
                 impl_->attempts, kMaxAttempts);
            return false;
        }
        // 最小距离阈值筛 good match（Lowe ratio 的简化替代）。
        std::sort(matches.begin(), matches.end(),
                  [](const cv::DMatch &a, const cv::DMatch &b) {
                      return a.distance < b.distance;
                  });
        const double min_dist = matches.front().distance;
        const double dist_thresh = std::max(2.0 * min_dist, 30.0);
        std::vector<cv::Point2f> pts_l, pts_r;
        for (const auto &m : matches) {
            if (m.distance > dist_thresh) break;
            pts_l.push_back(kp_l[m.queryIdx].pt);
            pts_r.push_back(kp_r[m.trainIdx].pt);
        }
        if (pts_l.size() < static_cast<size_t>(kMinKeypoints)) {
            LOGW("[CamAligner] good 匹配不足(%zu) attempt=%d/%d", pts_l.size(),
                 impl_->attempts, kMaxAttempts);
            return false;
        }

        cv::Mat mask;
        cv::Mat H = cv::findHomography(pts_r, pts_l, cv::RANSAC, 5.0, mask);
        const int inliers = mask.empty() ? 0 : cv::countNonZero(mask);
        if (H.empty() || inliers < kMinInliers) {
            LOGW("[CamAligner] RANSAC 内点不足(%d/%zu) attempt=%d/%d", inliers,
                 pts_l.size(), impl_->attempts, kMaxAttempts);
            return false;
        }

        impl_->H = H;
        // 半分辨率 warp 的等价矩阵 D = S·H·Z（S=diag(0.5,0.5,1)、Z=diag(2,2,1)）：
        // 使 warpPerspective(右半, warped_half, D) 的结果放大 2× 后与全分辨率 warped 对齐一致。
        cv::Mat S = (cv::Mat_<double>(3, 3) << 0.5, 0, 0, 0, 0.5, 0, 0, 0, 1);
        cv::Mat Z = (cv::Mat_<double>(3, 3) << 2, 0, 0, 0, 2, 0, 0, 0, 1);
        impl_->D = S * H * Z;
        impl_->ready = true;
        LOGI("[CamAligner] 标定成功 inliers=%d/%zu attempt=%d/%d", inliers,
             pts_l.size(), impl_->attempts, kMaxAttempts);
        return true;
    }

    void CamAligner::WarpBlend(const uint8_t *left_nv21, const uint8_t *right_nv21,
                               uint8_t *out_nv21, int w, int h, int thresh) {
        const size_t y_sz = static_cast<size_t>(w) * h;
        const size_t uv_sz = y_sz / 2;
        // 未就绪：安全回落，纯拷左路。
        if (!impl_->ready || impl_->H.empty()) {
            std::memcpy(out_nv21, left_nv21, y_sz + uv_sz);
            return;
        }

        const int t = thresh > 0 ? thresh : 1;
        cv::Mat L(h, w, CV_8UC1, const_cast<uint8_t *>(left_nv21));
        cv::Mat R(h, w, CV_8UC1, const_cast<uint8_t *>(right_nv21));

        // 仅首次或尺寸变化时分配，避免每帧 create() 开销
        if (impl_->warped_full.empty() || impl_->warped_full.cols != w ||
            impl_->warped_full.rows != h) {
            impl_->warped_full.create(h, w, CV_8UC1);
            impl_->out_y.create(h, w, CV_8UC1);
        }
        // 性能优化：warp 在半分辨率做（像素 1/4，warp 是本帧主成本），缩放交给 RGA（硬件免费）。
        // 流程：RGA 缩右→warpPerspective 半分辨率(矩阵 D)→RGA 放大回全分辨率→整数 blend。
        // D = S·H·Z 在 Calibrate 里预算好。RGA 缩放若失败则永久回退全分辨率 warp。
        if (impl_->use_half && !impl_->D.empty()) {
            const int hw = w / 2, hh = h / 2; // 320, 272
            if (impl_->right_half.empty() || impl_->right_half.cols != hw ||
                impl_->right_half.rows != hh) {
                impl_->right_half.create(hh, hw, CV_8UC1);
                impl_->warped_half.create(hh, hw, CV_8UC1);
            }
            bool ok = ResizeY(R.data, w, h, impl_->right_half.data, hw, hh);
            if (ok) {
                cv::warpPerspective(impl_->right_half, impl_->warped_half, impl_->D,
                                    cv::Size(hw, hh), cv::INTER_LINEAR,
                                    cv::BORDER_CONSTANT, cv::Scalar(0));
                ok = ResizeY(impl_->warped_half.data, hw, hh,
                             impl_->warped_full.data, w, h);
            }
            if (!ok) {
                impl_->use_half = false;
                LOGW("[CamAligner] 半分辨率 RGA 缩放失败，永久回退全分辨率 warp");
                cv::warpPerspective(R, impl_->warped_full, impl_->H, cv::Size(w, h),
                                    cv::INTER_LINEAR, cv::BORDER_CONSTANT, cv::Scalar(0));
            }
        } else {
            cv::warpPerspective(R, impl_->warped_full, impl_->H, cv::Size(w, h),
                                cv::INTER_LINEAR, cv::BORDER_CONSTANT, cv::Scalar(0));
        }

        // thresh 变化时重建 LUT，避免每像素整数除法
        if (t != impl_->last_thresh) {
            for (int d = 0; d < 256; ++d)
                impl_->weight_lut[d] = (d >= t) ? 0 : static_cast<uint8_t>(64 - (d * 64) / t);
            impl_->last_thresh = t;
        }

        // 单遍定点整数融合（LUT 查权重）：读左 Y、读 warped，写 out Y。一次过，无 float、无中间 Mat。
        // wi = LUT[D] ∈ [0,64]；out = 左 + (warped−左)·wi/128 = (1−wi/128)·左 + (wi/128)·warped，
        // 因 wi/128 ≤ 0.5 → 凸组合，结果天然 ∈[0,255]，无需 clamp。D≥t → wi=0 → 纯左路。
        const uint8_t *lp = L.ptr<uint8_t>();
        const uint8_t *rp = impl_->warped_full.ptr<uint8_t>();
        uint8_t *op = impl_->out_y.ptr<uint8_t>();
        const uint8_t *lut = impl_->weight_lut;
        const size_t n = y_sz;
        for (size_t i = 0; i < n; ++i) {
            const int l = lp[i];
            const int rr = rp[i];
            int d = l - rr;
            if (d < 0) d = -d; // D = |左 − warped|
            int wi = lut[d];   // LUT 查权重，免除法
            // 亮度自适应降权：亮区降低融合强度，抑制光点边缘扩散形成的光晕
            // 暗区(l≤128)全权→去噪；中亮(129..192)半权；高亮(>192)四分之一权
            if (l > 128) wi >>= 1;
            if (l > 192) wi >>= 1;
            op[i] = static_cast<uint8_t>(l + ((rr - l) * wi) / 128);
        }

        std::memcpy(out_nv21, impl_->out_y.data, y_sz);
        // UV 直接取左路（对齐区左右 UV 近似一致，免一次 warp）。
        std::memcpy(out_nv21 + y_sz, left_nv21 + y_sz, uv_sz);
    }

} // namespace remote_stream

#endif // PLATFORM_rk3576 || PLATFORM_mr527
