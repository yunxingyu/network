/**
 * @file app_controller.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief AppController 实现：主轮询循环 + 各子步骤。
 * @version 0.1
 * @date 2026-08-08
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "app/app_controller.h"

#include <chrono>
#include <cstring>
#include <unistd.h>

#include "ld_log.h"

namespace remote_stream {

AppController::AppController(AppConfig &cfg,
                             std::unique_ptr<ITokenProvider> token_provider,
                             bool force_enable)
    : cfg_(cfg),
      token_provider_(std::move(token_provider)),
      force_enable_(force_enable) {}

AppController::~AppController() = default;

// =========================================================================
//  Public API
// =========================================================================

void AppController::Run() {
  LOGI("进入常驻循环，轮询 remote_stream.yaml 控制推流启停 (间隔 1 秒)");

  while (!stop_flag_.load()) {
    // Reload 前保存主凭证旧值（用于静默续期 vs 重启的判断）
    std::string prev_primary = token_provider_->GetPrimaryToken(cfg_);
    cfg_.Reload();
    if (force_enable_) {
      cfg_.enable = true;
    }

    auto now_steady = std::chrono::steady_clock::now();
    auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      now_steady.time_since_epoch()).count();

    // ── Token 生命周期管理 ──
    HandleTokenPull(now_ms);
    HandleTokenExpired(now_ms);
    HandleCredentialExpiry(now_ms);

    // ── 凭证变更检测 ──
    HandleCredentialChange(prev_primary);

    // ── 凭证就绪 + 推流启停 ──
    if (cfg_.enable && !pipeline_.IsRunning()) {
      if (!EnsureCredentials()) {
        sleep(1);
        continue;
      }
    }
    HandleStreamControl();

    // ── 无客户端超时自动停推 ──
    HandleIdleTimeout();

    sleep(1);
  }
}

void AppController::Stop() {
  stop_flag_.store(true);
  pipeline_.Stop();  // 唤醒 RunLoop 中的 worker 线程
}

void AppController::Fini() {
  pipeline_.Stop();
  pipeline_.Fini();
}

// =========================================================================
//  Private: Token 生命周期
// =========================================================================

void AppController::HandleTokenPull(int64_t now_ms) {
  if (!pipeline_.IsRunning() || !pipeline_.TokenExpiring()
      || !token_provider_->CanFetch(cfg_)
      || token_from_config_) {
    return;
  }

  int elapsed_s = static_cast<int>((now_ms - last_pull_ts_) / 1000);
  if (elapsed_s < 2 || pull_fail_ >= 3) return;

  last_pull_ts_ = now_ms;
  LOGI("token 即将过期，%s Pull 获取新 token (第%d次)",
       token_provider_->Name(), pull_fail_ + 1);

  TokenCredentials cred;
  if (token_provider_->Fetch(cfg_, &cred, 3000) == 0 && cred.valid()) {
    pull_fail_ = 0;
    token_provider_->ApplyCredentials(cred, cfg_);

    std::string renew_token = !cred.token.empty() ? cred.token
                              : cred.rtc_token;
    if (!renew_token.empty()
        && pipeline_.UpdateToken(renew_token) == 0) {
      LOGI("Pull token 成功，已静默续期 (len=%zu)", renew_token.size());
      last_token_fp_ = token_provider_->CredentialFingerprint(cfg_);
    } else {
      LOGW("Pull token 成功但 UpdateToken 失败，回退重启");
      pipeline_.Stop(); pipeline_.Fini();
      running_transport_.clear();
    }
  } else {
    pull_fail_++;
    LOGW("Pull token 失败 (%d/3)，%s",
         pull_fail_,
         pull_fail_ >= 3 ? "已达上限，停止 Pull" : "2s 后重试");
  }
}

void AppController::HandleTokenExpired(int64_t now_ms) {
  if (!pipeline_.TokenExpired()
      || !token_provider_->CanFetch(cfg_)
      || token_from_config_) {
    return;
  }

  int elapsed_s = static_cast<int>((now_ms - last_expired_ts_) / 1000);
  if (elapsed_s < 2 || expired_fail_ >= 3) return;

  last_expired_ts_ = now_ms;
  LOGW("token 已过期 (ERR_TOKEN_EXPIRED)，%s Pull 新 token (第%d次)",
       token_provider_->Name(), expired_fail_ + 1);

  TokenCredentials cred;
  if (token_provider_->Fetch(cfg_, &cred, 3000) == 0 && cred.valid()) {
    LOGI("token 恢复成功，重建 pipeline");
    token_provider_->ApplyCredentials(cred, cfg_);
    expired_fail_ = 0;
  } else {
    expired_fail_++;
    LOGW("token 恢复 Pull 失败 (%d/3)，%s",
         expired_fail_,
         expired_fail_ >= 3 ? "已达上限，等待手动 Push" : "2s 后重试");
  }
  if (pipeline_.IsRunning()) {
    pipeline_.Stop();
    pipeline_.Fini();
  }
  running_transport_.clear();
  // 拉新成功记录新指纹：随后的 EnsureCredentials 启动前检查会跳过重复拉取；
  // 失败保持清空：指纹不匹配 → 启动前带 5s 退避再拉。
  if (expired_fail_ == 0) {
    last_token_fp_ = token_provider_->CredentialFingerprint(cfg_);
  } else {
    last_token_fp_.clear();
  }
}

void AppController::HandleCredentialExpiry(int64_t now_ms) {
  // 时间驱动到期刷新（供 KVS STS 等无 SDK 到期回调的后端）
  if (!token_provider_->CanFetch(cfg_) || token_from_config_) return;

  int64_t expiration = token_provider_->CredentialExpiration(cfg_);
  if (expiration <= 0) return;  // 后端不适用（0=无到期概念）

  // ⚠️ 必须用 system_clock（Unix 时间戳），expiration 是 Unix 秒；
  // steady_clock 从开机计时，二者相减结果无意义。
  int64_t now_s = std::chrono::duration_cast<std::chrono::seconds>(
                      std::chrono::system_clock::now().time_since_epoch())
                      .count();
  int64_t remaining = expiration - now_s;
  if (remaining > kCredentialRefreshLeadSec) return;

  // 失败退避：连续失败按 5s/10s/20s/40s/60s 指数退避。
  // 云凭证接口限流 60s/10 次，无退避的 ~2s 重试会打爆限流。
  if (cred_refresh_fails_ > 0) {
    int64_t backoff_s = static_cast<int64_t>(5) << std::min(cred_refresh_fails_ - 1, 3);
    if (backoff_s > 60) backoff_s = 60;
    if (now_ms - cred_refresh_fail_ts_ms_ < backoff_s * 1000) return;
  }

  // 节流：避免同一轮窗口内重复拉起
  int elapsed_s = static_cast<int>((now_ms - last_pull_ts_) / 1000);
  if (elapsed_s < 2) return;
  last_pull_ts_ = now_ms;

  LOGI("凭证剩余 %lld 秒到期，提前刷新（%s Pull）",
       (long long)remaining, token_provider_->Name());

  TokenCredentials cred;
  if (token_provider_->Fetch(cfg_, &cred, 3000) == 0 && cred.valid()) {
    cred_refresh_fails_ = 0;
    cred_refresh_fail_ts_ms_ = 0;
    LOGI("凭证刷新成功，重建 pipeline 使用新凭证");
    token_provider_->ApplyCredentials(cred, cfg_);
    // KVS 凭证变化需重建 pipeline（AWS credential provider 在 channel 创建时绑定）
    if (pipeline_.IsRunning()) {
      pipeline_.Stop();
      pipeline_.Fini();
    }
    running_transport_.clear();
    last_token_fp_.clear();
    // 下一轮 HandleStreamControl 会以新凭证重启 pipeline
  } else {
    cred_refresh_fails_++;
    cred_refresh_fail_ts_ms_ = now_ms;
    int64_t backoff_s = static_cast<int64_t>(5) << std::min(cred_refresh_fails_ - 1, 3);
    if (backoff_s > 60) backoff_s = 60;
    LOGW("凭证刷新失败（第 %d 次），%lld 秒后重试（凭证可能已过期，pipeline 依赖 SDK 报错）",
         cred_refresh_fails_, (long long)backoff_s);
  }
}

// =========================================================================
//  Private: 凭证变更检测
// =========================================================================

void AppController::HandleCredentialChange(const std::string &prev_primary) {
  std::string cur_fp = token_provider_->CredentialFingerprint(cfg_);
  bool cred_changed = pipeline_.IsRunning() && !last_token_fp_.empty()
                      && cur_fp != last_token_fp_;
  bool token_only = cred_changed
      && token_provider_->IsTokenOnlyChange(cfg_, prev_primary);

  // 后端热切换检测。不要求 pipeline 运行中：provider 对齐必须在 EnsureCredentials
  // 之前完成 —— 切换后端后若 Init 反复失败（如 kvs 无凭证），旧 provider 会拿
  // 旧后端的凭证"放行"，EnsureCredentials 误判 → Init 失败循环刷屏
  // （kvs_transport "No credential configured" 每秒一次）。
  if (!running_transport_.empty() && cfg_.transport_type != running_transport_) {
    if (pipeline_.IsRunning()) {
      LOGI("transport 切换 [%s] → [%s]，重启 pipeline",
           running_transport_.c_str(), cfg_.transport_type.c_str());
      pipeline_.Stop();
      pipeline_.Fini();
      running_transport_.clear();
      // 切换是显式操作，切换动作本身不计入"无客户端"时长：
      // 新后端首个客户端连上之前豁免计时（否则 Init + 客户端重连超 10s 必触发超时停推）。
      idle_skip_until_connect_ = true;
      idle_since_ms_ = 0;
    } else {
      // pipeline 未运行（如上次超时停推后切 transport）：直接记下新后端，
      // 下次启动走首次建连豁免；同时避免本分支每轮重复触发。
      running_transport_ = cfg_.transport_type;
      idle_skip_until_connect_ = true;
      idle_since_ms_ = 0;
    }
    // provider 立即对齐新后端（不管 Init 后续成败）：
    token_provider_ = CreateTokenProvider(cfg_.transport_type);
    LOGI("Token 提供者已切换: %s (can_fetch=%d)",
         token_provider_->Name(), token_provider_->CanFetch(cfg_) ? 1 : 0);
    return;
  }

  if (token_only) {
    std::string cur_primary = token_provider_->GetPrimaryToken(cfg_);
    LOGI("主凭证已变更 (len %zu→%zu)，尝试静默续期",
         prev_primary.size(), cur_primary.size());
    if (!cur_primary.empty()
        && pipeline_.UpdateToken(cur_primary) == 0) {
      LOGI("token 静默续期成功，连接不中断");
      last_token_fp_ = cur_fp;
    } else {
      LOGW("token 静默续期失败，回退为重启 pipeline");
      pipeline_.Stop();
      pipeline_.Fini();
      running_transport_.clear();
    }
  } else if (cred_changed) {
    LOGI("凭证已变更（非 token-only 或混合变更），重启 pipeline");
    pipeline_.Stop();
    pipeline_.Fini();
    running_transport_.clear();
  }
}

// =========================================================================
//  Private: 凭证就绪
// =========================================================================

bool AppController::EnsureCredentials() {
  bool has_config = token_provider_->HasConfigCredentials(cfg_);
  bool can_fetch  = token_provider_->CanFetch(cfg_);

  if (has_config) {
    // Pull 模式（can_fetch）：内存凭证可能来自上次 Fetch，需检查有效期。
    // 未过期 → 直接使用并保持 token_from_config_=false（允许后续时间驱动刷新）；
    // 即将过期 → 落入下方 Fetch 分支重新拉取。
    if (can_fetch) {
      int64_t expiration = token_provider_->CredentialExpiration(cfg_);
      if (expiration > 0) {
        // ⚠️ 必须用 system_clock（Unix 时间戳），expiration 是 Unix 秒
        int64_t now_s = std::chrono::duration_cast<std::chrono::seconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
        if (expiration - now_s > kCredentialRefreshLeadSec) {
          token_from_config_ = false;
          return true;  // 凭证仍有效，无需拉取
        }
        LOGI("凭证剩余 %lld 秒，启动前重新拉取",
             (long long)(expiration - now_s));
        // fall through：拉取新凭证
      } else {
        // expiration==0：该后端无到期概念（如 Agora 靠 SDK 回调静默续期）。
        // 运行期续期交给 SDK 过期恢复路径（on_error(109) → HandleTokenExpired → 拉新）。
        // 但启动时 yaml 里的 token 可能是 Push 遗留的旧值：Pull 模式下先拉一次新 token。
        // 用 last_token_fp_ 记忆"该凭证已拉取确认"，避免 Init 失败重试循环里每轮
        // 重复拉取刷屏（这正是本分支不无条件 fall through 的原因）。
        if (last_token_fp_ == token_provider_->CredentialFingerprint(cfg_)) {
          token_from_config_ = false;
          return true;  // 该凭证已确认新鲜，无需重复拉取
        }
        LOGI("配置凭证无到期信息，启动前拉取新 token（%s Pull）",
             token_provider_->Name());
        // fall through：拉取新凭证
      }
    } else {
      // Push 模式：凭证来自 yaml（如 Agora IoT 下发），不请求 Token 服务
      token_from_config_ = true;
      LOGI("使用配置文件凭证，不请求 Token 服务");
      return true;
    }
  }

  if (can_fetch) {
    token_from_config_ = false;
    LOGI("凭证未配置或即将过期，从 %s 服务拉取", token_provider_->Name());
    TokenCredentials cred;
    // 限流退避：失败后至少 5 秒再重试（接口限 60s/10 次，1s 重试会超限）
    auto now_ms_backoff = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now().time_since_epoch())
                              .count();
    if (cred_retry_ts_ms_ != 0 && now_ms_backoff - cred_retry_ts_ms_ < 5000) {
      return false;  // 未到重试时间
    }
    cred_retry_ts_ms_ = now_ms_backoff;

    if (token_provider_->Fetch(cfg_, &cred) == 0 && cred.valid()) {
      LOGI("初始凭证获取成功");
      token_provider_->ApplyCredentials(cred, cfg_);
      cred_retry_ts_ms_ = 0;
      // 记录新凭证指纹：expiration==0 分支靠它识别"已拉取确认"，
      // Init 失败重试循环里不再每轮重复拉取。
      last_token_fp_ = token_provider_->CredentialFingerprint(cfg_);
      return true;
    }
    LOGW("初始凭证获取失败，5 秒后重试");
    return false;
  }

  // 既无配置文件凭证也不支持 Pull（如 kvs 无 AKSK/IoT 证书/STS URL、agora 无 token/URL）。
  // 此前 return true 放行（为兼容 null provider 的 p2p 模式）——但 NullTokenProvider 的
  // HasConfigCredentials 恒 true，根本走不到这里；能到这里的都是"凭证必需的后端什么都没配"。
  // 放行会让 pipeline Init 每秒失败一次（kvs_transport "No credential configured" 刷屏），
  // 改为拦截重试：等 yaml 补齐凭证后 Reload 自然恢复（诊断日志 60s 节流防刷屏）。
  auto now_ms_warn = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::steady_clock::now().time_since_epoch())
                         .count();
  if (now_ms_warn - no_cred_warn_ts_ms_ >= 60000) {
    no_cred_warn_ts_ms_ = now_ms_warn;
    LOGW("无凭证且不支持 Pull（transport=%s）：kvs_credential_url 空=%d，sn 空=%d，AK/SK 空=%d",
         cfg_.transport_type.c_str(),
         cfg_.kvs.credential_url.empty() ? 1 : 0,
         cfg_.sn.empty() ? 1 : 0,
         (cfg_.kvs.access_key.empty() || cfg_.kvs.secret_key.empty()) ? 1 : 0);
  }
  return false;
}

// =========================================================================
//  Private: 推流启停
// =========================================================================

void AppController::HandleStreamControl() {
  if (cfg_.enable && !pipeline_.IsRunning()) {
    LOGI("enable=1，初始化并启动推流 (transport=%s)", cfg_.transport_type.c_str());
    if (pipeline_.Init(cfg_) == 0) {
      // 后端与上次运行的不同（含"超时停推后切 transport 再 enable"的路径）：
      // 视为后端切换，同样享受首次建连豁免。
      if (!running_transport_.empty() && running_transport_ != cfg_.transport_type) {
        idle_skip_until_connect_ = true;
      }
      pipeline_.Start();
      running_transport_ = cfg_.transport_type;
      idle_since_ms_ = 0;
      init_fail_log_ts_ms_ = 0;  // 启动成功，重置 Init 失败日志节流
      last_token_fp_ = token_provider_->CredentialFingerprint(cfg_);

      // 后端切换后重建 Token 提供者
      if (strcmp(token_provider_->Name(), running_transport_.c_str()) != 0) {
        token_provider_ = CreateTokenProvider(cfg_.transport_type);
        LOGI("Token 提供者已切换: %s (can_fetch=%d)",
             token_provider_->Name(), token_provider_->CanFetch(cfg_) ? 1 : 0);
      }
    } else {
      // 连续 Init 失败（后端配置缺失 / 网络中断等）时错误日志 60s 节流防刷屏；
      // 重试本身保持 1s（yaml 热加载补齐配置后最快恢复）。
      auto now_fail_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count();
      if (init_fail_log_ts_ms_ == 0 || now_fail_ms - init_fail_log_ts_ms_ >= 60000) {
        init_fail_log_ts_ms_ = now_fail_ms;
        LOGE("推流流水线初始化失败，1 秒后重试");
      }
      pipeline_.Fini();
      running_transport_.clear();
    }
  } else if (!cfg_.enable && pipeline_.IsRunning()) {
    LOGI("enable=0，停止推流");
    pipeline_.Stop();
    pipeline_.Fini();
    // running_transport_ 保留上次运行的后端：重启时若后端已变化则识别为切换。
    // 豁免标志清除：普通重新 enable 不豁免，无人连仍按 no_client_timeout_sec 自停。
    idle_skip_until_connect_ = false;
    idle_since_ms_ = 0;
  }
}

void AppController::HandleIdleTimeout() {
  // 超时禁用或 pipeline 未运行：跳过
  if (cfg_.no_client_timeout_sec <= 0 || !pipeline_.IsRunning()) {
    idle_since_ms_ = 0;
    return;
  }

  // -e 强制推流下 enable 每轮被强制回 true，写盘 enable=false 无效，
  // 自动停推只会形成 10 秒一次的"停→立即重启"循环，直接跳过。
  if (force_enable_) return;

  auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch())
                    .count();

  if (pipeline_.IsConnected()) {
    // 当前有客户端 → 重置超时计数器；后端切换后的首个客户端已连上，恢复常规计时
    idle_skip_until_connect_ = false;
    idle_since_ms_ = 0;
  } else {
    // 后端切换后的首次建连窗口：切换是显式操作，新后端 Init + 客户端重连
    // 往往超过 no_client_timeout_sec，直接计时会每次切换必触发超时停推。
    if (idle_skip_until_connect_) return;

    // 无客户端 → 计时（首次建连窗口、从未连上都统一走 timer）
    if (idle_since_ms_ == 0) {
      idle_since_ms_ = now_ms;
    }
    int64_t idle_sec = (now_ms - idle_since_ms_) / 1000;
    if (idle_sec >= cfg_.no_client_timeout_sec) {
      LOGI("无客户端已 %lld 秒（超时=%d 秒），自动停推以节省云网费用",
           (long long)idle_sec, cfg_.no_client_timeout_sec);

      // 写 enable=false 持久化，避免下轮拉起时又自动启动。
      // ⚠️ 必须从磁盘 Load 后仅改 enable：不能把内存 cfg_ 整份写回 ——
      // 内存里可能有 Pull 模式拉取的新 token，写回 yaml 会把临时凭证
      // 持久化成配置文件凭证，重启后残留过期 token。
      AppConfig save_cfg;
      if (save_cfg.Load() == 0) {
        save_cfg.enable = false;
        if (WriteConfig(kDefaultConfigPath, save_cfg)) {
          cfg_.enable = false;
          LOGI("remote_stream.yaml 已更新: enable=false（无客户端超时）");
        } else {
          LOGE("WriteConfig 失败，仅内存停推");
          cfg_.enable = false;
        }
      } else {
        LOGW("配置文件不可读（可能被编辑/删除），本次仅内存停推，不写盘");
        cfg_.enable = false;
      }

      pipeline_.Stop();
      pipeline_.Fini();
      // running_transport_ 保留：下次启动若换了后端（如测试下一分支）仍能识别为切换并豁免。
      idle_skip_until_connect_ = false;
      idle_since_ms_ = 0;
    }
  }
}

}  // namespace remote_stream
