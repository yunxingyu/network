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
#include "app/app_config.h"
#include "dev_model_status.h"
#include <nlohmann/json.hpp>
#include <unistd.h>

RemoteStreamService::RemoteStreamService() = default;

RemoteStreamService::~RemoteStreamService() { Stop(); }

/// 首次启动：运行时 remote_stream.yaml 缺失时，从出厂模板创建（已存在则不覆盖，
/// 保留 App 写入的 transport/ctl_* 运行态）。模板缺失/非法时跳过，退回
/// BuildCfgFromCmd 的自动创建行为，不影响 iot 启动。
static void EnsureRuntimeConfigFromTemplate() {
    constexpr const char *kPackagedDefault = "/oem/mowpack/configs/remote_stream.yaml";
    if (access(remote_stream::kDefaultConfigPath, F_OK) == 0) {
        return;
    }
    if (access(kPackagedDefault, F_OK) != 0) {
        LOGW("出厂模板不存在，跳过 remote_stream.yaml 创建: %s", kPackagedDefault);
        return;
    }

    remote_stream::AppConfig def;
    def.sn = MachineInfo::dev_sn;  // 机器 SN 优先，供 Load 内身份字段填充
    if (def.LoadFrom(kPackagedDefault) != 0) {
        LOGE("出厂模板解析失败: %s", kPackagedDefault);
        return;
    }
    def.ApplyRuntimeSn(MachineInfo::dev_sn);
    if (remote_stream::WriteConfig(remote_stream::kDefaultConfigPath, def)) {
        LOGI("remote_stream.yaml 由出厂模板创建: %s", remote_stream::kDefaultConfigPath);
    } else {
        LOGE("remote_stream.yaml 创建失败: %s", remote_stream::kDefaultConfigPath);
    }
}

void RemoteStreamService::OnInit() {
    if (daemon_) return;

    daemon_ = std::make_unique<remote_stream::RsDaemon>();
    daemon_->SetConfigPath(remote_stream::kDefaultConfigPath);
    daemon_->SetSn(MachineInfo::dev_sn);
#if IOT_PLATFORM == AWS_IOT
    // 凭证接口签名用设备证书私钥（与 AWS IoT MQTT 同一把 aws_mqtt.key）
    daemon_->SetDeviceKeyPath(MachineInfo::aws_key_path());
#endif
    LOGI("RemoteStreamService 初始化：SN=%s", MachineInfo::dev_sn.c_str());
    EnsureRuntimeConfigFromTemplate();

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

/// 根据 IoT 下发的 JSON 构建仅改 transport/ctl_* 瞬态字段的 AppConfig，其余字段从 yaml 现状读回
static remote_stream::AppConfig BuildCfgFromCmd(const nlohmann::json& j) {
  remote_stream::AppConfig cfg;
  // 机器 SN 是唯一权威：先注入再 Load，既用于鉴权，也用于身份字段填充，
  // 防止模板/旧机器的 sn、channel、room 等被原样写回。
  cfg.sn = MachineInfo::dev_sn;
  cfg.Load();  // 先加载当前完整配置，保留 token/license 等非控制字段
  cfg.ApplyRuntimeSn(MachineInfo::dev_sn);
#if IOT_PLATFORM == AWS_IOT
  // 写盘回放前保持宿主注入的私钥路径（与 SN 同口径，避免 yaml 空值覆盖）
  if (!MachineInfo::aws_key_path().empty()) {
    cfg.device_key_path = MachineInfo::aws_key_path();
  }
#endif
  if (cfg.sn.empty()) {
    LOGW("配置文件缺失且机器 SN 为空，自动创建的 remote_stream.yaml 将没有 sn");
  }

  std::string action = j.value("action", "");
  if (action == "switch") {
    std::string transport = j.value("transport", "");
    if (!transport.empty()) cfg.transport_type = transport;
  }
  // auto_join 只读（人工调试入口），程序不写：拉起/下线意图经瞬态 ctl_action 传达，
  // AppController 按 req_id 边沿消费（switch/start → run_intent_，stop → 下线）。
  cfg.ctl_action = action;
  // 指令 req_id 回显（瞬态）：新后端 Init 完成后随 remote_stream_state 上报，
  // 前端一键连接据此精确确认「哪一条指令」切换完成（见 stream_pipeline.cpp ReportState）
  cfg.ctl_req_id = j.value("req_id", "");
  // query 不改 yaml，仅触发状态上报
  return cfg;
}

void RemoteStreamService::HandleCtl(const nlohmann::json& j) {
    std::string action = j.value("action", "");
    LOGI("收到 IoT 推流指令: action=%s transport=%s req_id=%s",
         action.c_str(), j.value("transport", "").c_str(), j.value("req_id", "").c_str());

    if (action == "query") {
        // query 不改 yaml，仅触发状态上报（pipeline 已有 OnConnected 等上报）
        LOGI("query 指令：仅触发状态上报，不修改配置");
        return;
    }

    // switch / start / stop：落 yaml 持久化，唤醒 AppController 立即 Reload。
    remote_stream::AppConfig new_cfg = BuildCfgFromCmd(j);
    if (remote_stream::WriteConfig(remote_stream::kDefaultConfigPath, new_cfg)) {
        LOGI("remote_stream.yaml 已更新: transport=%s ctl_action=%s",
             new_cfg.transport_type.c_str(), new_cfg.ctl_action.c_str());

        // 立即回执（带 req_id）：同方案再切（transport 不变）时 remote_stream
        // 不重启、无 Init 上报，前端 waitSwitchAck 收不到回执 → 10s 超时中止
        // （实测 BUG）。指令源（本进程）直接回执：transport 用指令目标、req_id
        // 原样回显，streaming 沿用已知值（webapp 端只校验 transport + req_id）。
        // remote_stream Reload/重启后仍会以真实状态覆盖上报，二者并存不冲突。
        nlohmann::json ack = {
            {"transport", j.value("transport", new_cfg.transport_type)},
            {"streaming", DevModelStatus::remote_stream_state().value("streaming", 0)},
            {"req_id", j.value("req_id", "")},
        };
        DevModelStatus::remote_stream_state = ack;
        LOGI("立即回执 remote_stream_state: %s", ack.dump().c_str());

        // 同进程唤醒（毫秒级 Reload）：daemon 未启动时 NotifyConfigChanged 内部
        // 判空跳过 → AppController 自然回落到 1s 轮询，yaml 仍会被读到，无功能损失。
        NotifyConfigChanged();
    } else {
        LOGE("WriteConfig 失败: %s", remote_stream::kDefaultConfigPath);
    }
}
