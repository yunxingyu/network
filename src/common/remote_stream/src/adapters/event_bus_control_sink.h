/**
 * @file event_bus_control_sink.h
 * @brief IControlSink 适配器：将遥控指令经 EventBus 下发到 chassis。
 *        仅设备平台使用（链接 libmpc）；host 平台用 NullControlSink。
 */

#pragma once

#include <memory>
#include <string>

#include "control_sink.h"

class EventBus; // 前向声明（全局命名空间，定义在 libs/libmpc/event_bus.h）

namespace remote_stream {

    /// 控制指令 → EventBus 适配器。
    /// vel/home/exit 解析、限幅常量、EV_* 事件分发全部在此完成。
    /// rs_core 的 pipeline 只看到 IControlSink 接口。
    class EventBusControlSink : public IControlSink {
    public:
        EventBusControlSink();
        ~EventBusControlSink() override;

        void OnRemoteCommand(const std::string &raw_json) override;

    private:
        std::unique_ptr<::EventBus> bus_;
    };

} // namespace remote_stream
