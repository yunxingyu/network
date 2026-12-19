/**
 * @file shm_video_source.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 共享内存视频源，从 ShmSensorQueue 读取左中摄像头 YUV 帧
 * @version 0.1
 * @date 2026-06-25
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <memory>
#include <stddef.h>
#include <vector>

#include "shm_sensor_queue.h"
#include "video_source.h" // VideoFrame 统一定义

namespace remote_stream {

// 双摄融合支持的平台（有 CamAligner/OpenCV L2 路径）。host 不含（cam_aligner.cpp 不编 host）。
#if defined(PLATFORM_rk3576) || defined(PLATFORM_mr527)
#define RS_DUAL_CAM_PLATFORM 1
    class CamAligner; // L2 差分门控融合（cam_aligner.h），pImpl 藏 OpenCV，forward-decl 即可
#endif

    /**
     * @brief 从共享内存 HALF 队列读取左中摄像头 YUV 帧
     */
    class ShmVideoSource {
    public:
        ShmVideoSource();
        ~ShmVideoSource();

        /**
         * @brief 初始化共享内存视频源
         * @param resize_type IMAGE_RESIZE_HALF 或 IMAGE_RESIZE_QUARTER
         * @param merge_enable 双摄合并（rk3576 取 bit0+bit1、mr527 取 bit1+bit2，合成单帧）。属"后端重建生效"字段。
         * @param overlap_px L1 重叠宽；vshift_px 右路相对左路垂直偏移。
         * @param align_enable L2 差分门控融合（需 merge_enable；rk3576/mr527）；align_thresh 差分门限。
         * @return 0 成功，负数失败
         */
        int Init(int resize_type = IMAGE_RESIZE_HALF, bool merge_enable = false,
                 int overlap_px = 0, int vshift_px = 0,
                 bool align_enable = false, int align_thresh = 30);

        /**
         * @brief 释放资源
         */
        void Deinit();

        /**
         * @brief 非阻塞取帧
         * @param out 输出视频帧
         * @return 0 成功，-1 无数据，其他负数错误
         */
        int Pop(VideoFrame &out);

        /**
         * @brief 获取视频源实际分辨率（用于编码器初始化前确认尺寸）。
         *        内部会非阻塞取一帧，若共享内存暂无数据会短暂重试。
         *        目标路若已由 carrier 90° 旋转（rk3576 RGA / mr527 G2D，rotate_flag 置位），
         *        宽度即旋转后的横向尺寸；旧固件头部仍写旋转前竖图尺寸的场景在 Pop() 里已归一。
         * @param width  输出宽
         * @param height 输出高
         * @return 0 成功，负数失败
         */
        int GetActualSize(int &width, int &height);

        /// 采集队列累计丢帧数（本进程读者落后、环形队列被覆盖丢帧时增长）
        int64_t QueueLossCount() {
            return queue_ ? queue_->GetCameraLossCount(resize_type_) : 0;
        }

    private:
        std::unique_ptr<ShmSensorQueue> queue_;
        CameraFrame frame_;
        std::vector<uint8_t> buffer_;
        // 双摄合并缓冲（rk3576/mr527 用；host 不用但保留无害）。每路旋转/对齐后为 640×544 NV21。
        std::vector<uint8_t> rotate_buf_;  // 左路
        std::vector<uint8_t> rotate_buf2_; // 右路
        std::vector<uint8_t> merge_buf_;   // 合并输出画布（L1: (1280−O)×544；L2: 640×544）
        int resize_type_{IMAGE_RESIZE_HALF};
        bool merge_enable_{false};
        int overlap_px_{0};        // L1 重叠宽（旋转后坐标系，已向上取整到 16 的倍数）
        int vshift_px_{0};         // 右路相对左路垂直偏移（+向下）
        bool align_enable_{false}; // L2 差分门控融合开关（rk3576/mr527，需 merge_enable）
        int align_thresh_{30};     // L2 差分门限（亮度差）
        bool inited_{false};
#ifdef RS_DUAL_CAM_PLATFORM
        // L2 差分门控融合（需 merge_enable+align_enable）。host 无（cam_aligner.cpp 不编 host）。
        std::unique_ptr<CamAligner> aligner_;
        enum class L2State { COLLECTING,
                             READY,
                             FAILED } align_state_{L2State::COLLECTING};
#endif

#if defined(PLATFORM_mr527)
        // mr527 4 路：bit0 左 / bit1 左中 / bit2 右中 / bit3 右。左中+右中 rotate_enable=true，
        // carrier G2D 已把 544×640 旋转成 640×544（置 rotate_flag 对应 bit），rs 直接按 640×544 解释。
        static constexpr uint8_t kCameraBit_ = 0x02; // 单路选 bit1(左中)
        static constexpr size_t kCameraIndex_ = 1;
        static constexpr uint8_t kMergeBit_ = 0x06; // 合并 bit1(左中) | bit2(右中)
        static constexpr size_t kLeftIndex_ = 1;    // 物理左（左中）在 packed payload 路序
        static constexpr size_t kRightIndex_ = 2;   // 物理右（右中）—— 物理顺序以设备实拍为准
#else
        // rk3576 2 路：bit0=左中(/dev/video31) / bit1=右中(/dev/video22)，左右定义见 carrier
        // 2026-09 修正（含摄像头左右互换）。两路 rotate_enable=true，carrier RGA 已把 544×640
        // 旋转成 640×544（置 rotate_flag 对应 bit），rs 无需再旋转。
        static constexpr uint8_t kCameraBit_ = 0x01; // 单路选 bit0(左中)
        static constexpr size_t kCameraIndex_ = 0;
        static constexpr uint8_t kMergeBit_ = 0x03; // bit0(左) | bit1(右)
        static constexpr size_t kLeftIndex_ = 0;    // 物理左 = bit0(左中)
        static constexpr size_t kRightIndex_ = 1;   // 物理右 = bit1(右中)
#endif
    };

} // namespace remote_stream