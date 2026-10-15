/**
 * @file frame_rotator.cpp
 * @brief 平台专用帧旋转实现。
 */

#include "pipeline/frame_rotator.h"

#include <cstdio>
#include <cstring>

#include "ld_log.h"

#if defined(PLATFORM_rk3576)
#include "im2d.h"
#endif

namespace remote_stream {

    const uint8_t *FrameRotator::Rotate(const uint8_t *data, int w, int h,
                                        std::vector<uint8_t> &out_buf) {
#if defined(PLATFORM_rk3576)
        const size_t rot_bytes = static_cast<size_t>(w) * h * 3 / 2;
        if (out_buf.size() < rot_bytes) out_buf.resize(rot_bytes);

        rga_buffer_t src = wrapbuffer_virtualaddr(
            const_cast<uint8_t *>(data), w, h, RK_FORMAT_YCrCb_420_SP);
        rga_buffer_t dst = wrapbuffer_virtualaddr(
            out_buf.data(), h, w, RK_FORMAT_YCrCb_420_SP);
        im_rect sr{}, dr{};
        if (imcheck(src, dst, sr, dr, IM_HAL_TRANSFORM_ROT_90) == IM_STATUS_NOERROR &&
            imrotate(src, dst, IM_HAL_TRANSFORM_ROT_90) == IM_STATUS_SUCCESS) {
            return out_buf.data();
        }
        LOGW("FrameRotator: RGA 90° 旋转失败，回退原帧 %dx%d", w, h);
        return data;
#elif defined(PLATFORM_mr527)
        // mr527 carrier G2D 已旋转，直接拷贝
        const size_t nv21 = static_cast<size_t>(w) * h * 3 / 2;
        if (out_buf.size() < nv21) out_buf.resize(nv21);
        std::memcpy(out_buf.data(), data, nv21);
        (void)w;
        (void)h;
        return out_buf.data();
#else
        // host: no-op, just copy
        const size_t nv21 = static_cast<size_t>(w) * h * 3 / 2;
        if (out_buf.size() < nv21) out_buf.resize(nv21);
        std::memcpy(out_buf.data(), data, nv21);
        return out_buf.data();
#endif
    }

} // namespace remote_stream
