/**
 * @file shm_frame_reader.h
 * @brief 共享内存帧读取器：从 ShmSensorQueue 读取原始 CameraFrame，
 *        校验 capture_flag + 帧尺寸，提取目标摄像头 YUV 载荷。
 *        从 ShmVideoSource 拆分（R14）。
 */

#pragma once

#include <cstdint>
#include <stddef.h>

#include "shm_sensor_queue.h"

namespace remote_stream {

    /// 共享内存帧读取器（平台无关：rk3576 / mr527 通过编译期常量区分）
    class ShmFrameReader {
    public:
        ShmFrameReader() = default;
        ~ShmFrameReader();

        /// 初始化队列 + 缓冲区
        /// @return 0 成功，负数失败
        int Init(int resize_type);

        /// 释放资源
        void Deinit();

        /// 非阻塞取帧，校验 capture_flag、帧尺寸后提取目标路 YUV。
        /// @param out_data  输出：指向帧载荷的指针
        /// @param out_len   输出：帧载荷字节数
        /// @param out_w     输出：帧宽（CameraFrameHead.width）
        /// @param out_h     输出：帧高（CameraFrameHead.height）
        /// @param out_ts_us 输出：帧时间戳（微秒）
        /// @return 0 成功，负数失败（-1 无数据，-2 无效头，-3 目标路未采集，-4 垃圾帧，-5 载荷不足）
        int Pop(const uint8_t *&out_data, size_t &out_len,
                int &out_w, int &out_h, uint64_t &out_ts_us);

    private:
        std::unique_ptr<ShmSensorQueue> queue_;
        CameraFrame frame_;
        std::vector<uint8_t> buffer_;
        int resize_type_{IMAGE_RESIZE_HALF};
        bool inited_{false};

        // 平台编译期常量（定义见 shm_video_source.h）
        static constexpr uint8_t kCameraBit_ =
#if defined(PLATFORM_mr527)
            0x02; // bit1(左中)
#else
            0x01; // bit0
#endif
        static constexpr size_t kCameraIndex_ =
#if defined(PLATFORM_mr527)
            1;
#else
            0;
#endif
    };

} // namespace remote_stream
