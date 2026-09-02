/**
 * @file remote_stream_service.h
 * @brief RsDaemon 薄包装：注入 network 侧适配器，启动/停止推流。
 *        全部运行时逻辑在 RsDaemon 内部。
 */

#pragma once

#include <atomic>
#include <memory>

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

    /// 配置变更即时唤醒：EventBusService 写盘后直调（同进程，替代 EV_REMOTE_STREAM_CTL
    /// 副本事件回环）；daemon 未启动时判空跳过（AppController 回落 1s 轮询）。
    void NotifyConfigChanged();

private:
    std::unique_ptr<remote_stream::RsDaemon> daemon_;
    std::atomic<bool> running_{false};
};
