/**
 * @file shm_video_source_adapter.h
 * @brief IVideoSource 适配器：将 ShmVideoSource 包装为 IVideoSource 接口。
 *        独立进程模式使用；network 宿主有自己的一份副本。
 */

#pragma once

#include <memory>

#include "video_source.h"

namespace remote_stream {

    class ShmVideoSource; // 前向声明，避免 include shm_video_source.h

    /// ShmVideoSource → IVideoSource 适配器
    class ShmVideoSourceAdapter : public IVideoSource {
    public:
        ShmVideoSourceAdapter();
        ~ShmVideoSourceAdapter() override;

        int Init() override;
        void Deinit() override;
        int Pop(VideoFrame &out) override;
        int GetActualSize(int &width, int &height) override;

    private:
        std::unique_ptr<ShmVideoSource> impl_;
    };

} // namespace remote_stream
