/**
 * @file dev_model_state_sink.h
 * @brief IStateSink 宿主实现：把 remote_stream 推流状态直写设备物模型。
 *        取代旧路径（pipeline → EventBus EV_REMOTE_STREAM_STATE → event_service →
 *        DevModelStatus）：rs_core 与物模型同进程，状态无需绕跨进程总线回环。
 */

#pragma once

#include <string>

#include "state_sink.h"

namespace remote_stream {

    /// 推流状态 → DevModelStatus::remote_stream_state 直写（network 宿主侧实现）
    class DevModelStateSink : public IStateSink {
    public:
        void OnStateReport(const std::string &json) override;
    };

} // namespace remote_stream
