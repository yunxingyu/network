/**
 * @file state_sink.h
 * @brief 推流状态上报下沉接口（依赖反转）。
 *        rs_core 定义此接口；宿主侧提供实现（DevModelStateSink / NullStateSink）。
 *        状态 JSON（{transport, streaming, viewers, req_id?}）由 pipeline 产出后经此接口
 *        交给宿主侧直写设备物模型，不再绕跨进程 EventBus 回环
 *        （旧路径：pipeline → EV_REMOTE_STREAM_STATE → event_service → DevModelStatus）。
 *        本头文件仅含 C++ 标准类型，不依赖任何平台 SDK 头（守红线）。
 */

#pragma once

#include <string>

namespace remote_stream {

    /**
     * @brief 推流状态上报下沉接口。
     *
     * 连接回调 / Init 完成后由 pipeline 调用。宿主侧实现通常把 JSON 写入
     * DevModelStatus::remote_stream_state（network 与 rs_core 同进程，直写即可）。
     * 合约：rs_core 仅产出原始 JSON 字符串，不解析、不感知物模型。
     */
    class IStateSink {
    public:
        virtual ~IStateSink() = default;

        /// 上报一条推流状态（UTF-8 JSON，如 {"transport":"kvs","streaming":1,"viewers":0}）
        /// @param json 状态 JSON 原文
        virtual void OnStateReport(const std::string &json) = 0;
    };

    /// 空状态下沉（host 平台 / 无物模型时使用，等价丢弃）
    class NullStateSink : public IStateSink {
    public:
        void OnStateReport(const std::string &) override {}
    };

} // namespace remote_stream
