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

private:
    std::unique_ptr<remote_stream::RsDaemon> daemon_;
    std::atomic<bool> running_{false};
};
