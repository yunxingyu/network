/**
 * @file frame_rotator.h
 * @brief 平台专用帧旋转器：rk3576 用 RGA 硬件旋转，mr527 交换宽高（carrier G2D 已旋转）。
 *        从 ShmVideoSource 拆分（R14）。
 */

#pragma once

#include <cstdint>
#include <stddef.h>
#include <vector>

namespace remote_stream {

    /// 帧旋转器——平台编译期选择旋转策略
    class FrameRotator {
    public:
        /// 旋转一帧 NV21 到内部缓冲区。
        /// rk3576：RGA 90° 旋转；mr527/mr527(指定路)：swap w/h；host：no-op。
        /// @param data    输入 NV21 数据
        /// @param w, h    输入宽高
        /// @param out_buf 输出缓冲区（内部 resize 到目标尺寸）
        /// @return 旋转后数据指针（指向 out_buf 内部，失败返回 data 原值）
        static const uint8_t *Rotate(const uint8_t *data, int w, int h,
                                     std::vector<uint8_t> &out_buf);
    };

} // namespace remote_stream
