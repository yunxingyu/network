/**
 * @file remote_stream_service.h
 * @brief RsDaemon 薄包装：注入 network 侧适配器，启动/停止推流。
 *        全部运行时逻辑在 RsDaemon 内部。
 */

#pragma once

#include <atomic>
#include <memory>
#include <nlohmann/json.hpp>

#include "model_manager.h"
#include "model_remote_stream.h"

namespace remote_stream {
    class RsDaemon;
}

class RemoteStreamService : public IModelRemoteStream {
public:
    static RemoteStreamService *Instance() {
        return dynamic_cast<RemoteStreamService *>(
            ModelManager::Instance()->RemoteStreamModel().get());
    }

    RemoteStreamService();
    ~RemoteStreamService();

    void OnInit() override;
    void Start() override;
    void Stop() override;

    void StartMonitor() { Start(); }
    bool IsStreaming() const;
    void SetForceEnable(bool on);

    /// 配置变更即时唤醒：HandleCtl 写盘后调用（同进程）；daemon 未启动时判空
    /// 跳过（AppController 回落 1s 轮询）。
    void NotifyConfigChanged();

    /// IoT 推流控制指令入口（action=switch/start/stop/query）：ctrl_handle 同进程
    /// 直调（替代原 EV_REMOTE_STREAM_CTL 经 zhub 的事件回环）。内部完成 yaml 落盘
    /// + 物模型回执 + NotifyConfigChanged 唤醒 AppController 毫秒级 Reload。
    void HandleCtl(const nlohmann::json& j);

private:
    std::unique_ptr<remote_stream::RsDaemon> daemon_;
    std::atomic<bool> running_{false};
};
