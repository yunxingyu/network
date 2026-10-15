/**
 * @file shm_frame_reader.cpp
 * @brief ShmFrameReader 实现：从 ShmSensorQueue 读取并校验原始帧。
 */

#include "pipeline/shm_frame_reader.h"

#include <cstring>

#include "ld_log.h"

namespace remote_stream {

    ShmFrameReader::~ShmFrameReader() { Deinit(); }

    int ShmFrameReader::Init(int resize_type) {
        if (inited_) return 0;
        resize_type_ = resize_type;

        queue_ = std::make_unique<ShmSensorQueue>();

        size_t buf_size = 0;
        if (resize_type_ == IMAGE_RESIZE_ORIGIN)
            buf_size = 9124840;
        else if (resize_type_ == IMAGE_RESIZE_HALF)
            buf_size = 2200000;
        else
            buf_size = 600000;
        buffer_.resize(buf_size);

        frame_.buf = buffer_.data();
        frame_.max_len = static_cast<uint32_t>(buffer_.size());

        inited_ = true;
        LOGI("ShmFrameReader 初始化完成, resize=%d buf=%zu", resize_type_, buf_size);
        return 0;
    }

    void ShmFrameReader::Deinit() {
        queue_.reset();
        buffer_.clear();
        frame_.buf = nullptr;
        frame_.max_len = 0;
        inited_ = false;
    }

    int ShmFrameReader::Pop(const uint8_t *&out_data, size_t &out_len,
                            int &out_w, int &out_h, uint64_t &out_ts_us) {
        if (!inited_ || !queue_) return -1;

        int ret = queue_->PopAllCameraData(resize_type_, frame_);
        if (ret != 0) return -1;

        if (frame_.head.len <= sizeof(CameraFrameHead)) {
            LOGW("ShmFrameReader: 无效帧头长度 %u", frame_.head.len);
            return -2;
        }

        uint8_t capture_flag = frame_.head.capture_flag;
        if ((capture_flag & kCameraBit_) == 0) {
            LOGW("ShmFrameReader: 目标摄像头(bit=%02x)未采集, flag=%u", kCameraBit_, capture_flag);
            return -3;
        }

        size_t per_camera_len = (frame_.head.len - sizeof(CameraFrameHead));
        size_t single_yuv =
            static_cast<size_t>(frame_.head.width) * frame_.head.height * 3 / 2;

        if (frame_.head.width == 0 || frame_.head.height == 0 ||
            single_yuv == 0 || single_yuv > per_camera_len ||
            single_yuv > buffer_.size()) {
            LOGW("ShmFrameReader: 垃圾帧已丢弃 %ux%u len=%u payload=%zu single=%zu",
                 frame_.head.width, frame_.head.height, frame_.head.len,
                 per_camera_len, single_yuv);
            return -4;
        }

        if (per_camera_len < (kCameraIndex_ + 1) * single_yuv) {
            LOGW("ShmFrameReader: 载荷不足取第%zu路 payload=%zu need=%zu",
                 kCameraIndex_, per_camera_len, (kCameraIndex_ + 1) * single_yuv);
            return -5;
        }

        out_data = frame_.buf + sizeof(CameraFrameHead) + kCameraIndex_ * single_yuv;
        out_len = single_yuv;
        out_w = frame_.head.width;
        out_h = frame_.head.height;
        out_ts_us = frame_.head.time_stamp;
        return 0;
    }

} // namespace remote_stream
