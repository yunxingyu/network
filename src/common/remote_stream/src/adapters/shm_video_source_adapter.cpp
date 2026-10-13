/**
 * @file shm_video_source_adapter.cpp
 * @brief ShmVideoSourceAdapter 实现。
 */

#include "shm_video_source_adapter.h"

#include "pipeline/shm_video_source.h"

namespace remote_stream {

    ShmVideoSourceAdapter::ShmVideoSourceAdapter()
        : impl_(std::make_unique<ShmVideoSource>()) {}

    ShmVideoSourceAdapter::~ShmVideoSourceAdapter() = default;

    int ShmVideoSourceAdapter::Init() {
        return impl_->Init();
    }

    void ShmVideoSourceAdapter::Deinit() {
        impl_->Deinit();
    }

    int ShmVideoSourceAdapter::Pop(VideoFrame &out) {
        return impl_->Pop(out);
    }

    int ShmVideoSourceAdapter::GetActualSize(int &width, int &height) {
        return impl_->GetActualSize(width, height);
    }

} // namespace remote_stream
