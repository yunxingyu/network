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
                                 bool force_enable,
                                 std::shared_ptr<IStateSink> state_sink)
        : cfg_(cfg),
          token_provider_(std::move(token_provider)),
          state_sink_(std::move(state_sink)),
          force_enable_(force_enable) {
        // 记录初始 provider 归属。NullTokenProvider 的 Name() 恒为 "null"
        // （覆盖 p2p/self_webrtc/未知后端），归属按配置的 transport 记。
        provider_transport_ = (std::string(token_provider_->Name()) == "null")
                                  ? cfg_.transport_type
                                  : token_provider_->Name();
        // 状态上报下沉绑定到 pipeline（Init 之前完成；未注入则 pipeline 仅打日志）
        pipeline_.SetStateSink(state_sink_.get());
    }

    AppController::~AppController() = default;

    // =========================================================================
    //  Public API
    // =========================================================================

    void AppController::Run() {
        LOGI("进入常驻循环，轮询 remote_stream.yaml 控制推流启停 (间隔 1 秒，写盘直调唤醒即时生效)");

        while (!stop_flag_.load()) {
            // Reload 前保存主凭证旧值（用于静默续期 vs 重启的判断）
            std::string prev_primary = token_provider_->GetPrimaryToken(cfg_);
            cfg_.Reload();
            // -e 强制推流：绕过 auto_join 只读语义，意图每轮恒置位（等价调试常开）
            if (force_enable_) {
                cfg_.auto_join = true; // 仅内存（不写盘）：绕过只读语义的调试常开
                run_intent_ = true;
            }

            auto now_steady = std::chrono::steady_clock::now();
            auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                              now_steady.time_since_epoch())
                              .count();

            // ── Token 生命周期管理 ──
            HandleTokenPull(now_ms);
            HandleTokenExpired(now_ms);
            HandleCredentialExpiry(now_ms);

            // ── 凭证变更检测 ──
            HandleCredentialChange(prev_primary);

            // ── 新控制指令 → 拉起/下线意图（auto_join 只读，程序不写盘）──
            // 回执由 event_service（指令源）立即上报（带新 req_id），此处只消费意图：
            //   switch/start → run_intent_ 置位 + 豁免 idle 计时（等 viewer 连上恢复计时）
            //   stop         → run_intent_ 清除（HandleStreamControl 下轮下线）
            // auto_join 字段只属于人工调试（边沿触发，见下）。
            if (!cfg_.ctl_req_id.empty() && cfg_.ctl_req_id != last_req_id_) {
                last_req_id_ = cfg_.ctl_req_id;
                auto_join_latch_ = false; // 新指令解锁调试边沿（auto_join=true 可再触发一次）
                if (cfg_.ctl_action == "stop") {
                    run_intent_ = false;
                    LOGI("stop 指令 req_id=%s → 运行意图清除", cfg_.ctl_req_id.c_str());
                } else {
                    run_intent_ = true;              // 内存运行意图：本条指令要求推流
                    idle_skip_until_connect_ = true; // 首个客户端连上后清除（HandleIdleTimeout）
                    idle_since_ms_ = 0;
                    LOGI("拉起指令 req_id=%s（%s）→ 运行意图置位（transport=%s）",
                         cfg_.ctl_req_id.c_str(), cfg_.ctl_action.c_str(), cfg_.transport_type.c_str());
                }
            }

            // ── auto_join 调试入口（边沿触发）──
            // 语义：auto_join 只读，人工改 true = 强制拉起一次调试（含 KVS 待命场景）。
            // 程序绝不写 auto_join —— 下线只改内存 run_intent_，无写盘 → 无双写竞争。
            // latch 防死循环：拉起后无人下线（run_intent_ 清除），auto_join 仍=true
            // 不得反复重启推流；人工改回 false（或新 req_id）才解锁再触发。
            if (cfg_.auto_join && !auto_join_latch_) {
                auto_join_latch_ = true;
                if (!run_intent_) {
                    run_intent_ = true;
                    idle_skip_until_connect_ = true;
                    idle_since_ms_ = 0;
                    LOGI("auto_join=1（调试入口，边沿触发一次）→ 运行意图置位");
                }
            } else if (!cfg_.auto_join && auto_join_latch_) {
                auto_join_latch_ = false; // 人工复位 → 允许下次 true 再触发
                LOGI("auto_join 已人工置回 false（调试复位）");
            }

            // ── 凭证就绪 + 推流启停 ──
            if (run_intent_ && !pipeline_.IsRunning()) {
                if (!EnsureCredentials()) {
                    sleep(1);
                    continue;
                }
            }
            HandleStreamControl();

            // ── 拉起豁免超时（防幽灵 switch 常驻烧费）──
            // switch/auto_join 拉起后豁免 idle 计时等 viewer；若 viewer 永远不来
            // （指令重发/网络异常），豁免会永久挂起 → 设备常驻在线烧费。
            // 豁免超 60s 仍无 viewer → 视为幽灵拉起，撤销豁免（idle 计时接管，自然下线）。
            if (idle_skip_until_connect_ && !pipeline_.IsRunning()) {
                idle_skip_until_connect_ = false; // pipeline 没起来（Init 失败）：豁免撤销
            } else if (idle_skip_until_connect_ && idle_exempt_since_ms_ == 0) {
                idle_exempt_since_ms_ = now_ms;
            } else if (idle_skip_until_connect_ &&
                       now_ms - idle_exempt_since_ms_ > 60000) {
                idle_skip_until_connect_ = false;
                idle_exempt_since_ms_ = 0;
                LOGW("拉起后 60s 无 viewer，撤销豁免（幽灵拉起），恢复 idle 计时");
            }
            if (!idle_skip_until_connect_) idle_exempt_since_ms_ = 0;

            // ── 无客户端超时自动停推 ──
            HandleIdleTimeout();

            // 条件变量等待 1s：event_service 写盘后直调 NotifyConfigChanged() 打断等待
            // → 立即进入下一轮 Reload（毫秒级生效，代替最长 1s 轮询延迟）。
            // 停推写盘（HandleIdleTimeout 内 Load→Write 快照窗口）也被同轮 req_id 豁免拦下。
            {
                std::unique_lock<std::mutex> lk(wake_mtx_);
                wake_cv_.wait_for(lk, std::chrono::seconds(1),
                                  [this] { return wake_stopped_.load(); });
            }
        }
    }

    // ── 配置变更即时唤醒 ─────────────────────────────────────────────────────

    void AppController::WakeMainLoop() {
        // 仅唤醒，不动 wake_stopped_（它只由 Stop() 置位，作为主循环 wait 谓词的
        // 退出标志；配置变更唤醒走 notify 本身，无需谓词）。
        wake_cv_.notify_all();
    }

    void AppController::Stop() {
        stop_flag_.store(true);
        // 打断主循环的 1s 条件变量等待，立即检查 stop_flag_ 退出
        {
            std::lock_guard<std::mutex> lk(wake_mtx_);
            wake_stopped_ = true;
        }
        wake_cv_.notify_all();
        pipeline_.Stop(); // 唤醒 RunLoop 中的 worker 线程
    }

    void AppController::Fini() {
        pipeline_.Stop();
        pipeline_.Fini();
    }

    // =========================================================================
    //  Private: Token 生命周期
    // =========================================================================

    void AppController::HandleTokenPull(int64_t now_ms) {
        if (!pipeline_.IsRunning() || !pipeline_.TokenExpiring() || !token_provider_->CanFetch(cfg_) || token_from_config_) {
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
            if (!renew_token.empty() && pipeline_.UpdateToken(renew_token) == 0) {
                LOGI("Pull token 成功，已静默续期 (len=%zu)", renew_token.size());
                last_token_fp_ = token_provider_->CredentialFingerprint(cfg_);
            } else {
                LOGW("Pull token 成功但 UpdateToken 失败，回退重启");
                pipeline_.Stop();
                pipeline_.Fini();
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
        if (!pipeline_.TokenExpired() || !token_provider_->CanFetch(cfg_) || token_from_config_) {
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
        if (expiration <= 0) return; // 后端不适用（0=无到期概念）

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
            token_provider_->ApplyCredentials(cred, cfg_);
            // Agora 融合 token：优先静默续期（agora_rtc_renew_token），不重建 pipeline，
            // 避免 900s 到期断流重连；KVS 临时凭证绑定 channel 创建（UpdateToken 不支持）→ 重建。
            std::string renew_token = !cred.token.empty() ? cred.token : cred.rtc_token;
            if (!renew_token.empty() && pipeline_.IsRunning() &&
                pipeline_.UpdateToken(renew_token) == 0) {
                LOGI("凭证刷新成功，已静默续期 (len=%zu)，pipeline 不重启", renew_token.size());
                last_token_fp_ = token_provider_->CredentialFingerprint(cfg_);
                return;
            }
            LOGI("凭证刷新成功，重建 pipeline 使用新凭证");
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
    //  Private: Token 提供者与后端对齐
    // =========================================================================

    // 将 Token 提供者对齐到当前配置的 transport。
    // 必须在任何凭证拉取之前调用：切换后端时要先换 provider，再用新 provider 拉凭证；
    // 否则旧后端（如 KVS）凭证失败会把"切换到其他方案"一起卡死。
    // NullTokenProvider 的 Name() 恒为 "null"（p2p/self_webrtc/未知后端共用），
    // 因此用 provider_transport_ 记录归属，而不是直接比较 Name()。
    void AppController::AlignTokenProviderToTransport() {
        if (cfg_.transport_type == provider_transport_) {
            return;
        }

        LOGI("Token 提供者切换 [%s] → [%s]", provider_transport_.c_str(),
             cfg_.transport_type.c_str());
        token_provider_ = CreateTokenProvider(cfg_.transport_type);
        provider_transport_ = cfg_.transport_type;

        // 旧后端的凭证拉取退避/节流状态不能带到新后端：切换后应立刻允许为新后端
        // 拉一次凭证，且不受旧后端限流退避（cred_retry_ts_ms_ 等）影响。
        cred_retry_ts_ms_ = 0;
        cred_refresh_fails_ = 0;
        cred_refresh_fail_ts_ms_ = 0;
        pull_fail_ = 0;
        expired_fail_ = 0;
        last_pull_ts_ = 0;
        last_expired_ts_ = 0;
        last_token_fp_.clear();

        LOGI("Token 提供者已切换: %s (can_fetch=%d)", token_provider_->Name(),
             token_provider_->CanFetch(cfg_) ? 1 : 0);
    }

    // =========================================================================
    //  Private: 凭证变更检测
    // =========================================================================

    void AppController::HandleCredentialChange(const std::string &prev_primary) {
        std::string cur_fp = token_provider_->CredentialFingerprint(cfg_);
        bool cred_changed = pipeline_.IsRunning() && !last_token_fp_.empty() && cur_fp != last_token_fp_;
        bool token_only = cred_changed && token_provider_->IsTokenOnlyChange(cfg_, prev_primary);

        // 后端热切换检测。provider 归属以 provider_transport_ 为准，不能依赖
        // running_transport_ 非空：pipeline 从未启动（如 KVS 凭证拉取失败）时也必须
        // 立即切走 provider，否则旧 provider 会继续拉旧后端凭证，把切换其他方案一起卡死。
        const bool provider_mismatch = (cfg_.transport_type != provider_transport_);
        const bool running_mismatch =
            (!running_transport_.empty() && cfg_.transport_type != running_transport_);
        if (provider_mismatch || running_mismatch) {
            if (pipeline_.IsRunning()) {
                LOGI("transport 切换 [%s] → [%s]，重启 pipeline",
                     running_transport_.c_str(), cfg_.transport_type.c_str());
                pipeline_.Stop();
                pipeline_.Fini();
                running_transport_.clear();
            } else {
                // pipeline 未运行（如上次超时停推后切 transport）：直接记下新后端，
                // 下次启动走首次建连豁免；同时避免本分支每轮重复触发。
                running_transport_ = cfg_.transport_type;
            }
            // 切换是显式操作，切换动作本身不计入"无客户端"时长：
            // 新后端首个客户端连上之前豁免计时（否则 Init + 客户端重连超 10s 必触发超时停推）。
            idle_skip_until_connect_ = true;
            idle_since_ms_ = 0;
            // 关键：先对齐 provider（并清掉旧后端拉取退避），再进入后续
            // EnsureCredentials 拉新后端凭证；旧后端凭证失败不得影响切换。
            AlignTokenProviderToTransport();
            return;
        }

        if (token_only) {
            std::string cur_primary = token_provider_->GetPrimaryToken(cfg_);
            LOGI("主凭证已变更 (len %zu→%zu)，尝试静默续期",
                 prev_primary.size(), cur_primary.size());
            if (!cur_primary.empty() && pipeline_.UpdateToken(cur_primary) == 0) {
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
        // 防御：provider 必须归属当前配置的 transport。切换后端的时序窗口里若尚未对齐，
        // 先重建 provider —— 禁止用旧后端的 provider 发凭证请求（旧后端凭证失败会阻塞切换）。
        AlignTokenProviderToTransport();

        bool has_config = token_provider_->HasConfigCredentials(cfg_);
        bool can_fetch = token_provider_->CanFetch(cfg_);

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
                        return true; // 凭证仍有效，无需拉取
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
                        return true; // 该凭证已确认新鲜，无需重复拉取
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
                return false; // 未到重试时间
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
        if (run_intent_ && !pipeline_.IsRunning()) {
            LOGI("运行意图有效，初始化并启动推流 (transport=%s)", cfg_.transport_type.c_str());
            if (pipeline_.Init(cfg_) == 0) {
                // 后端与上次运行的不同（含"超时停推后切 transport 再拉起"的路径）：
                // 视为后端切换，同样享受首次建连豁免。
                if (!running_transport_.empty() && running_transport_ != cfg_.transport_type) {
                    idle_skip_until_connect_ = true;
                }
                pipeline_.Start();
                running_transport_ = cfg_.transport_type;
                idle_since_ms_ = 0;
                init_fail_log_ts_ms_ = 0; // 启动成功，重置 Init 失败日志节流
                last_token_fp_ = token_provider_->CredentialFingerprint(cfg_);

                // 后端切换后重建 Token 提供者
                if (strcmp(token_provider_->Name(), running_transport_.c_str()) != 0) {
                    token_provider_ = CreateTokenProvider(cfg_.transport_type);
                    provider_transport_ = cfg_.transport_type;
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
        } else if (!run_intent_ && pipeline_.IsRunning()) {
            LOGI("运行意图已清除，停止推流");
            pipeline_.Stop();
            pipeline_.Fini();
            // running_transport_ 保留上次运行的后端：重启时若后端已变化则识别为切换。
            // 豁免标志清除：无人连仍按 no_client_timeout_sec 自停语义一致。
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

        // -e 强制推流：意图恒置位，idle/viewer_gone 停推只形成"停→立即重启"循环，跳过。
        if (force_enable_) return;

        // ── transport 下线请求（省费方案 B：观众全离开即完全下线）──
        // Zego/Agora 停推去抖到期后经 OnError(9001) 请求：不留房间/频道在线（产品红线：
        // 在线也计费）。去抖在 transport 层已完成，直接下线（比 no_client_timeout_sec 快且准）。
        // 不依赖计时器：比 no_client_timeout_sec 快且准（观众离开即触发）。
        // 二次连接：AWS switch（写盘直调毫秒级唤醒）→ 新 req_id → 重新拉起。
        bool viewer_gone = pipeline_.ViewerGone();

        auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now().time_since_epoch())
                          .count();

        if (pipeline_.IsConnected()) {
            // 当前有客户端 → 重置超时计数器；后端切换后的首个客户端已连上，恢复常规计时
            idle_skip_until_connect_ = false;
            idle_since_ms_ = 0;
        } else if (viewer_gone) {
            // transport 已确认观众全离开（含去抖），跳过计时直接下线。
            // ⚠️ 陈旧 9001 防护：9001 生成于"观众离开"时刻，但同窗口内可能有新 switch
            // 拉起（req_id 边沿 → run_intent_）。若 viewer_join 尚未到达（Init 进行中，
            // IsConnected=false），此刻下线会杀死刚拉起的意图 → 二次连接死锁。
            // 规则：viewer_gone 只对"上一代会话"有效——拉起后（req_id 消费时刻起）
            // 在豁免窗口内（idle_skip_until_connect_=true，即 viewer 尚未连上）不消费
            // OnAllViewersLeft；等 viewer 真正连上（IsConnected → 豁免清除）后，新一代
            // 观众离开会再产生新信号。
            // 豁免窗口内的信号属上一代残留，直接丢弃并清标记。
            if (idle_skip_until_connect_) {
                LOGW("viewer_gone 在拉起豁免窗口内到达（上一代残留，丢弃），等 viewer 连上");
                pipeline_.SetViewerGone(false); // 丢弃：防下轮重复触发
            } else {
                ShutdownPipeline("transport 请求（观众全离开）");
            }
            return;
        } else {
            // 后端切换后的首次建连窗口：切换是显式操作，新后端 Init + 客户端重连
            // 往往超过 no_client_timeout_sec，直接计时会每次切换必触发超时停推。
            if (idle_skip_until_connect_) return;

            // 无客户端 → 计时（首次建连窗口、从未连上都统一走 timer）
            if (idle_since_ms_ == 0) {
                idle_since_ms_ = now_ms;
            }
            int64_t idle_sec = (now_ms - idle_since_ms_) / 1000;
            if (idle_sec < cfg_.no_client_timeout_sec) return;
            LOGI("无客户端已 %lld 秒（超时=%d 秒），自动停推以节省云网费用",
                 (long long)idle_sec, cfg_.no_client_timeout_sec);
            ShutdownPipeline("无客户端超时");
        }
    }

    void AppController::ShutdownPipeline(const char *reason) {
        // auto_join 只读语义（调试入口）：下线仅清内存运行意图 + 停 pipeline，**不写盘**。
        // yaml 的 auto_join 保持人工设定值；下次拉起靠新 req_id（switch/start）或
        // 人工改 auto_join 边沿。由此 idle 停推/方案 B 下线与 event_service 写盘
        // 不再有双写竞争（此前多轮 bug 的根源）。
        pipeline_.Stop();
        pipeline_.Fini();
        run_intent_ = false; // 清运行意图：HandleStreamControl 不再拉起（防死循环）
        // running_transport_ 保留：下次启动若换了后端仍能识别为切换。
        idle_skip_until_connect_ = false;
        idle_since_ms_ = 0;
        LOGI("pipeline 已下线（%s），运行意图清除（auto_join 不写盘）", reason);
    }

} // namespace remote_stream
