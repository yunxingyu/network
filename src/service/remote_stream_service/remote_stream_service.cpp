/**
 * @file remote_stream_service.cpp
 * @brief RsDaemon 薄包装：注入适配器 → RunAsync。全部运行时逻辑在 RsDaemon 内部。
 */

#include "remote_stream_service.h"

#include "adapters/event_bus_control_sink.h"
#include "adapters/ld_log_sink.h"
#include "adapters/shm_video_source_adapter.h"
#include "dev_model_state_sink.h"
#include "ld_log.h"
#include "machine_info.h"
#include "rs_daemon.h"

RemoteStreamService::RemoteStreamService() = default;

RemoteStreamService::~RemoteStreamService() { Stop(); }

void RemoteStreamService::OnInit() {
    if (daemon_) return;

    daemon_ = std::make_unique<remote_stream::RsDaemon>();
    daemon_->SetConfigPath("/userdata/mp_data/remote_stream.yaml");
    daemon_->SetSn(MachineInfo::dev_sn);
    LOGI("RemoteStreamService 初始化：SN=%s", MachineInfo::dev_sn.c_str());

    // 注入适配器（network 提供宿主能力：共享内存 / EventBus / 物模型直写 / ld_log）
    daemon_->SetVideoSource(std::make_shared<remote_stream::ShmVideoSourceAdapter>());
    daemon_->SetControlSink(std::make_shared<remote_stream::EventBusControlSink>());
    daemon_->SetStateSink(std::make_shared<remote_stream::DevModelStateSink>());
    daemon_->SetLogSink(std::make_shared<remote_stream::LdLogSink>());

    LOGI("RemoteStreamService 初始化完成（RsDaemon 就绪）");
}

void RemoteStreamService::Start() {
    if (!daemon_ || running_) return;
    running_ = true;
    daemon_->RunAsync();
    LOGI("RemoteStreamService 后台线程已启动");
}

void RemoteStreamService::Stop() {
    if (daemon_) daemon_->Stop();
    running_ = false;
}

bool RemoteStreamService::IsStreaming() const {
    return running_.load();
}

void RemoteStreamService::SetForceEnable(bool on) {
    if (daemon_) daemon_->SetForceEnable(on);
}

void RemoteStreamService::NotifyConfigChanged() {
    if (daemon_) daemon_->NotifyConfigChanged();
}
