/**
 * @file shm_video_source.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 共享内存视频源实现
 * @version 0.1
 * @date 2026-06-25
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "pipeline/shm_video_source.h"

#include <chrono>
#include <cstring>
#include <thread>

#include "ld_log.h"

#if defined(PLATFORM_rk3576)
#include "im2d.h" // RGA im2d: wrapbuffer_virtualaddr / imcheck / imrotate
#endif
#ifdef RS_DUAL_CAM_PLATFORM
#include "cam_aligner.h" // L2 差分门控融合（OpenCV），rk3576/mr527
#endif

namespace remote_stream {

    ShmVideoSource::ShmVideoSource() = default;

    ShmVideoSource::~ShmVideoSource() {
        Deinit();
    }

    int ShmVideoSource::Init(int resize_type, bool merge_enable,
                             int overlap_px, int vshift_px,
                             bool align_enable, int align_thresh) {
        if (inited_) {
            return 0;
        }
        resize_type_ = resize_type;
        merge_enable_ = merge_enable;
        overlap_px_ = overlap_px;
        vshift_px_ = vshift_px;
        align_enable_ = align_enable;
        align_thresh_ = align_thresh;
#ifdef RS_DUAL_CAM_PLATFORM
        if (align_enable_) {
            aligner_ = std::make_unique<CamAligner>();
        }
#endif
        queue_ = std::make_unique<ShmSensorQueue>();

        // 分配单帧缓冲区，必须能装下"一整帧" = CameraFrameHead(22B) + 全部摄像头 YUV。
        // ⚠️ 不能用 libs/libmpc/src/shm_sensor_queue.cpp 里的 CAMERA_*_SHM_SIZE——那是
        //    ring 槽位预留粒度，不是单帧字节数。实测 MR527 (4 路) HALF 帧 head.len
        //    = 22 + 4×544×640×1.5 ≈ 2.09MB；旧值 1606000(按 2 路估) < 实际帧长，触发
        //    ShmMpmcFrame::PopFrame 的截断分支"丢头取尾"——跳过帧开头的 CameraFrameHead、
        //    只回填帧尾 YUV 字节，于是 *(CameraFrameHead*)frame.buf 解出 width/height 全是
        //    亮度值(0x7D81=32129)、capture_flag=0x80 之类垃圾帧。RK3576(2 路≈1.04MB)
        //    不超 1.6MB 故从未踩到，所以同代码 RK 正常、MR527 翻车。
        size_t buf_size = 0;
        if (resize_type_ == IMAGE_RESIZE_ORIGIN) {
            buf_size = 9124840;
        } else if (resize_type_ == IMAGE_RESIZE_HALF) {
            buf_size = 2200000; // ≥ MR527 4 路×544×640×1.5 + 22B head(实测 2089942)
        } else {
            buf_size = 600000; // ≥ MR527 4 路×272×320×1.5 + 22B head(≈522262)
        }
        buffer_.resize(buf_size);

        frame_.buf = buffer_.data();
        frame_.max_len = static_cast<uint32_t>(buffer_.size());

        inited_ = true;
        LOGI("ShmVideoSource 初始化完成, resize_type=%d, buf_size=%zu, merge_enable=%d, overlap=%d, vshift=%d, align=%d, thresh=%d",
             resize_type_, buf_size, merge_enable_ ? 1 : 0, overlap_px_, vshift_px_,
             align_enable_ ? 1 : 0, align_thresh_);
        return 0;
    }

    void ShmVideoSource::Deinit() {
        queue_.reset();
        buffer_.clear();
        frame_.buf = nullptr;
        frame_.max_len = 0;
        rotate_buf_.clear();
        rotate_buf2_.clear();
        merge_buf_.clear();
#ifdef RS_DUAL_CAM_PLATFORM
        aligner_.reset();
        align_state_ = L2State::COLLECTING;
#endif
        inited_ = false;
    }

    int ShmVideoSource::Pop(VideoFrame &out) {
        if (!inited_ || !queue_) {
            return -1;
        }

        int ret = queue_->PopAllCameraData(resize_type_, frame_);
        if (ret != 0) {
            return -1; // 无数据
        }

        // frame_.head.len 包含 CameraFrameHead + 所有摄像头载荷
        if (frame_.head.len <= sizeof(CameraFrameHead)) {
            LOGW("无效的摄像头帧长度: %u", frame_.head.len);
            return -2;
        }

        // capture_flag 的 bit i 对应生产端 camera_nodes_ 第 i 路（见 carrier/src/camera/camera.cpp
        // 的构造初始化与 SET_BIT(capture_flag, camera_i)）。HALF 队列下 read_index = camera_i*2：
        //   mr527 4 路：bit0 左 / bit1 左中(rotate_enable=true) / bit2 右中(rotate_enable=true) / bit3 右
        //   rk3576 2 路（2026-09 carrier 修正左右定义后）：
        //     camera_i=0(bit0/偏移0): 左中 LEFT_MIDDLE  /dev/video31 (rotate_enable=true → RGA 旋转)
        //     camera_i=1(bit1/偏移1): 右中 RIGHT_MIDDLE /dev/video22 (rotate_enable=true → RGA 旋转)
        // 目标路由编译期常量 kCameraBit_/kCameraIndex_ 决定（定义在头文件）。
        // 该路是否已被 carrier 旋转看 head.rotate_flag 的同 bit（旋转后数据物理为 640×544）。
        uint8_t capture_flag = frame_.head.capture_flag;
        if ((capture_flag & kCameraBit_) == 0) {
            LOGW("目标摄像头(bit=%02x)未采集, capture_flag=%u", kCameraBit_, capture_flag);
            return -3;
        }

        size_t per_camera_len = (frame_.head.len - sizeof(CameraFrameHead));
        size_t single_yuv =
            static_cast<size_t>(frame_.head.width) * frame_.head.height * 3 / 2;
        // 垃圾帧防御：共享内存里若为陈旧/未初始化数据（设备充电未采集、或上次进程残留），
        // head.width/height 可能是离谱值（实测出现过 33154x32385）。此时 single_yuv 既不可能
        // 落进实际载荷，也超不出缓冲区；直接丢弃，避免把垃圾送进编码器。
        if (frame_.head.width == 0 || frame_.head.height == 0 ||
            single_yuv == 0 || single_yuv > per_camera_len ||
            single_yuv > buffer_.size()) {
            LOGW("可疑帧已丢弃: %ux%u head.len=%u payload=%zu single_yuv=%zu",
                 frame_.head.width, frame_.head.height, frame_.head.len, per_camera_len,
                 single_yuv);
            return -4;
        }
        // HALF 队列把多路摄像头 YUV 打包在一起（RK3576=2 路，MR527=4 路）。
        // 取目标路 kCameraIndex_：payload 必须能容纳到 (index+1) 帧，否则越界。
        if (per_camera_len < (kCameraIndex_ + 1) * single_yuv) {
            LOGW("载荷不足以取第 %zu 路: payload=%zu < %zu*single_yuv=%zu",
                 kCameraIndex_, per_camera_len, kCameraIndex_ + 1,
                 (kCameraIndex_ + 1) * single_yuv);
            return -5;
        }

        // 帧头宽高语义归一（carrier 完成 90° 旋转时数据物理即横向 640×544）：
        //   新 carrier：头部直接写旋转后尺寸（640×544）；
        //   旧 carrier：头部写旋转前尺寸（544×640），靠 rotate_flag 让消费端自己交换。
        // 统一成"载荷真实尺寸"：旋转位置位后仍呈竖图（宽<高）即判为旧固件，交换一次。
        // 不归一的话新固件会被再交换一次 → 编码器按竖图解释横图（画面转 90°）。
        const bool cam_rotated = (frame_.head.rotate_flag & kCameraBit_) != 0;
        uint16_t head_w = frame_.head.width;
        uint16_t head_h = frame_.head.height;
        if (cam_rotated && head_w < head_h) std::swap(head_w, head_h);

        // 双摄合并路径（merge_enable_）：取 kLeftIndex_ + kRightIndex_ 两路 → 产出两路 640×544 NV21
        // → L2 差分门控融合(align) 或 L1 重叠淡入。前置条件不满足 → LOGW 并继续下方单路逻辑（回落）。
        // rk3576：bit0=左中(/dev/video31)、bit1=右中(/dev/video22)。
        // mr527 ：bit1=左中、bit2=右中。
        // 两平台的两路 rotate_enable 均为 true，carrier 已旋转成 640×544，rs 直接 memcpy
        // （rotate_flag 未置位的旧帧才由 rs 兜底做 RGA 旋转）。
        if (merge_enable_) {
            const uint8_t *merge_payload = frame_.buf + sizeof(CameraFrameHead);
            const bool both_captured = (capture_flag & kMergeBit_) == kMergeBit_;
            const size_t max_idx = kLeftIndex_ > kRightIndex_ ? kLeftIndex_ : kRightIndex_;
            const bool enough_payload = per_camera_len >= (max_idx + 1) * single_yuv;
            if (both_captured && enough_payload) {
                // 旋转后(横)尺寸 rw×rh=640×544 用于对齐/拼接与输出标注；旋转前(竖)尺寸 sw×sh=544×640
                // 仅兜底 RGA 用。已旋转时头部即横向尺寸（head_w/head_h），未旋转时头部是竖图。
                const int rw = cam_rotated ? head_w : head_h; // 640
                const int rh = cam_rotated ? head_h : head_w; // 544
                const int sw = rh;                            // 544（旋转前宽）
                const int sh = rw;                            // 640（旋转前高）
                const uint8_t *cam_left = merge_payload + kLeftIndex_ * single_yuv;
                const uint8_t *cam_right = merge_payload + kRightIndex_ * single_yuv;
                // carrier 旋转成功才置位；未置位（旧帧/RGA 失败）时 rk3576 由 rs 兜底旋转。
                const bool merge_rotated =
                    (frame_.head.rotate_flag & kMergeBit_) == kMergeBit_;

                // 产出一路"640×544 NV21"并返回其地址：
                //   carrier 已旋转：数据物理即 640×544，直接引用 shm 载荷（frame_.buf 是
                //     PopFrame 的私有副本，本帧内有效），免掉每帧 2×522KB 的重复 memcpy。
                //   rk3576 未旋转：原始 sw×sh(544×640) 用 RGA 90° 旋转到 dst 后返回 dst.data()；
                //   其它平台未旋转：沿用拷贝到 dst 的行为。
                auto prepare_one = [merge_rotated](const uint8_t *src, int sw, int sh,
                                                   std::vector<uint8_t> &dst) -> const uint8_t * {
                    if (merge_rotated) return src;
                    const size_t nv21 = static_cast<size_t>(sw) * sh * 3 / 2; // = 640×544×1.5
                    if (dst.size() < nv21) dst.resize(nv21);
#if defined(PLATFORM_rk3576)
                    rga_buffer_t rsrc = wrapbuffer_virtualaddr(
                        const_cast<uint8_t *>(src), sw, sh, RK_FORMAT_YCrCb_420_SP);
                    rga_buffer_t rdst = wrapbuffer_virtualaddr(
                        dst.data(), sh, sw, RK_FORMAT_YCrCb_420_SP);
                    im_rect sr{}, dr{};
                    if (imcheck(rsrc, rdst, sr, dr, IM_HAL_TRANSFORM_ROT_90) ==
                            IM_STATUS_NOERROR &&
                        imrotate(rsrc, rdst, IM_HAL_TRANSFORM_ROT_90) ==
                            IM_STATUS_SUCCESS) {
                        return dst.data();
                    }
                    return nullptr;
#else
                    std::memcpy(dst.data(), src, nv21);
                    return dst.data();
#endif
                };

                const uint8_t *left_rot = prepare_one(cam_left, sw, sh, rotate_buf_);
                const uint8_t *right_rot = prepare_one(cam_right, sw, sh, rotate_buf2_);
                if (left_rot && right_rot) {
#ifdef RS_DUAL_CAM_PLATFORM
                    // L2 差分门控融合（align_enable_）：两路 640×544 NV21（left_rot/right_rot）。
                    // 启动 ORB+RANSAC 标定 right→left homography，每帧 warp 右路对齐左路、逐像素差分门控：
                    // 吻合处(地面/远景)0.5 均值去噪、偏移大处(近景)退回纯左路 → 无重影。输出 640×544。
                    if (align_enable_ && aligner_) {
                        const size_t a_nv21 = static_cast<size_t>(rw) * rh * 3 / 2;
                        if (merge_buf_.size() < a_nv21) merge_buf_.resize(a_nv21);
                        if (align_state_ == L2State::COLLECTING) {
                            aligner_->Calibrate(left_rot, right_rot, rw, rh);
                            if (aligner_->Ready()) {
                                align_state_ = L2State::READY;
                                LOGI("[L2] CamAligner 标定完成，进入差分门控融合");
                            } else if (aligner_->Exhausted()) {
                                align_state_ = L2State::FAILED;
                                LOGW("[L2] CamAligner 标定失败(特征点/内点不足)，回落纯左路");
                            }
                        }
                        if (align_state_ == L2State::READY) {
                            aligner_->WarpBlend(left_rot, right_rot,
                                                merge_buf_.data(), rw, rh, align_thresh_);
                        } else {
                            // COLLECTING / FAILED：纯左路。
                            std::memcpy(merge_buf_.data(), left_rot, a_nv21);
                        }
                        out.data = merge_buf_.data();
                        out.len = a_nv21;
                        out.width = rw;
                        out.height = rh;
                        out.timestamp_us = frame_.head.time_stamp;
                        return 0;
                    }
#endif // RS_DUAL_CAM_PLATFORM

                    // L1 重叠交叉淡入：重叠宽 O（旋转后坐标系）。向上取整到 16 的倍数，
                    // panorama 宽 = 2*rw - O 保持 16 对齐（MPP/cedar stride 要求；x264 无此约束但不影响）。
                    // O=0 → 退化为硬拼接（输出 2*rw）。O>0 → 输出更窄、重叠带渐变融合。
                    int overlap = overlap_px_;
                    if (overlap < 0) overlap = 0;
                    if (overlap >= rw) overlap = rw;
                    overlap = (overlap + 15) & ~15;                          // 向上取整到 16 的倍数
                    const int pano_w = rw * 2 - overlap;                     // 输出宽（16 对齐）
                    const int left_end = rw - overlap;                       // 纯左结束列 = 重叠带起始列
                    const size_t y_plane = static_cast<size_t>(rw) * rh;     // 单路 Y 平面 640×544
                    const size_t uv_rows = static_cast<size_t>(rh) / 2;      // 272
                    const size_t merge_y = static_cast<size_t>(pano_w) * rh; // panorama Y 平面
                    const size_t merge_total =
                        merge_y + static_cast<size_t>(pano_w) * uv_rows;
                    if (merge_buf_.size() < merge_total) merge_buf_.resize(merge_total);
                    uint8_t *md = merge_buf_.data();
                    const uint8_t *r0 = left_rot;  // 左路
                    const uint8_t *r1 = right_rot; // 右路

                    // 每行三段拼接：[纯左 memcpy][重叠带 cross-fade][纯右 memcpy]。
                    // 重叠带第 ci 列：alpha=ci/overlap 由左→右，blended=(l*(overlap-ci)+r*ci)/overlap。
                    // vshift：右路整体下移 vshift（+向下）时，panorama 行 y 取右路行 y-vshift 对齐（clamp）。
                    // 色度垂直半采样，chroma 行偏移 = vshift/2。Y 与色度（NV21 交错 VU 逐字节）同公式。
                    const int vshift = vshift_px_;
                    auto luma_ry = [rh, vshift](int y) -> int {
                        int ry = y - vshift;
                        if (ry < 0) ry = 0;
                        if (ry >= rh) ry = rh - 1;
                        return ry;
                    };
                    // Y 平面
                    for (int y = 0; y < rh; ++y) {
                        uint8_t *drow = md + static_cast<size_t>(y) * pano_w;
                        const uint8_t *lrow = r0 + static_cast<size_t>(y) * rw;
                        const uint8_t *rrow = r1 + static_cast<size_t>(luma_ry(y)) * rw;
                        if (left_end > 0) memcpy(drow, lrow, left_end); // 纯左
                        if (overlap > 0) {                              // 重叠带
                            for (int ci = 0; ci < overlap; ++ci) {
                                int l = lrow[left_end + ci];
                                int rr = rrow[ci];
                                drow[left_end + ci] = static_cast<uint8_t>(
                                    (l * (overlap - ci) + rr * ci) / overlap);
                            }
                        }
                        if (left_end > 0) memcpy(drow + rw, rrow + overlap, left_end); // 纯右
                    }
                    // 色度平面（半高）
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
                    out.timestamp_us = frame_.head.time_stamp;
                    return 0;
                }
                LOGW("双摄合并 准备两路失败(carrier 已旋转则拷贝/rk3576 兜底 RGA 旋转)，回落单路 %dx%d",
                     sw, sh);
            } else {
                LOGW("双摄合并条件不满足(both=%d enough=%d capture_flag=%u payload=%zu)，回落单路",
                     both_captured ? 1 : 0, enough_payload ? 1 : 0, capture_flag, per_camera_len);
            }
        }

        out.data = frame_.buf + sizeof(CameraFrameHead) + kCameraIndex_ * single_yuv;
        out.len = single_yuv;
        out.timestamp_us = frame_.head.time_stamp;
        // head_w/head_h 已归一为载荷真实尺寸（见上面的宽高语义说明），直接采信；
        // 对已旋转数据不能再转一次（会转成 180°/竖屏）。
        out.width = head_w;
        out.height = head_h;

#if defined(PLATFORM_rk3576)
        if (!cam_rotated) {
            // 兜底：rotate_flag 未置位（旧固件 carrier 不旋转），用 RGA 硬件把 544×640 真·转 90°
            // 到 rotate_buf_ 再交换宽高；不改 carrier，避免影响感知/算法等其他共享内存消费方。
            const size_t rot_bytes =
                static_cast<size_t>(out.width) * out.height * 3 / 2;
            if (rotate_buf_.size() < rot_bytes) {
                rotate_buf_.resize(rot_bytes);
            }
            rga_buffer_t src = wrapbuffer_virtualaddr(
                const_cast<uint8_t *>(out.data), out.width, out.height,
                RK_FORMAT_YCrCb_420_SP);
            rga_buffer_t dst = wrapbuffer_virtualaddr(
                rotate_buf_.data(), out.height, out.width,
                RK_FORMAT_YCrCb_420_SP);
            im_rect src_rect{};
            im_rect dst_rect{};
            if (imcheck(src, dst, src_rect, dst_rect, IM_HAL_TRANSFORM_ROT_90) ==
                    IM_STATUS_NOERROR &&
                imrotate(src, dst, IM_HAL_TRANSFORM_ROT_90) == IM_STATUS_SUCCESS) {
                out.data = rotate_buf_.data();
                std::swap(out.width, out.height);
            } else {
                LOGW("RGA 90° 旋转失败，回退未旋转帧 %dx%d", out.width, out.height);
            }
        }
#endif
        return 0;
    }

    int ShmVideoSource::GetActualSize(int &width, int &height) {
        if (!inited_ || !queue_) {
            return -1;
        }
        VideoFrame frame;
        // 共享内存可能暂无数据，非阻塞重试最多 500ms。
        for (int retry = 0; retry < 50; ++retry) {
            if (Pop(frame) == 0) {
                width = frame.width;
                height = frame.height;
                return 0;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return -1;
    }

} // namespace remote_stream