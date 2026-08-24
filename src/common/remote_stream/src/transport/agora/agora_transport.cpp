/**
 * @file agora_transport.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 声网 RTSA SDK 传输后端实现（StreamTransport 接口的 Agora 实现）。
 * @version 0.1
 * @date 2026-06-29
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "agora_transport.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "ld_log.h"
#include "registry/stream_transport_registry.h"
#include "transport_backend.h"
#include "credential_provider.h"
#include "control_channel.h"
#include "rtm_control_channel.h"
#include "agora_config.h"
#include "transport_config.h"

namespace remote_stream {

// ---------------------------------------------------------------------------
// connection_id_t → AgoraTransport* 映射
//
// Agora C-API 的回调是裸函数指针、不带 user-data，无法直接还原 this。
// 用一张静态 map 按 conn_id 查回实例，替代旧的单一 s_instance_ 全局指针，
// 从而支持多实例（如将来双通道推流）。Init 成功建连后注册，Fini 前注销。
// ---------------------------------------------------------------------------
namespace {

std::mutex &ConnMapMutex() {
  static std::mutex m;
  return m;
}

std::unordered_map<connection_id_t, AgoraTransport *> &ConnMap() {
  static std::unordered_map<connection_id_t, AgoraTransport *> m;
  return m;
}

AgoraTransport *FindByConnId(connection_id_t conn_id) {
  std::lock_guard<std::mutex> lock(ConnMapMutex());
  auto it = ConnMap().find(conn_id);
  return it == ConnMap().end() ? nullptr : it->second;
}

// C 语言回调桥接函数：按 conn_id 查表后分发到对应实例
void __on_join_channel_success(connection_id_t conn_id, uint32_t uid, int elapsed_ms) {
  if (auto *t = FindByConnId(conn_id)) t->OnJoinChannelSuccess(conn_id, uid, elapsed_ms);
}
void __on_reconnecting(connection_id_t conn_id) {
  if (auto *t = FindByConnId(conn_id)) t->OnReconnecting(conn_id);
}
void __on_connection_lost(connection_id_t conn_id) {
  if (auto *t = FindByConnId(conn_id)) t->OnConnectionLost(conn_id);
}
void __on_rejoin_channel_success(connection_id_t conn_id, uint32_t uid, int elapsed_ms) {
  if (auto *t = FindByConnId(conn_id)) t->OnRejoinChannelSuccess(conn_id, uid, elapsed_ms);
}
void __on_user_joined(connection_id_t conn_id, uint32_t uid, int elapsed_ms) {
  LOGI("[conn-%u] 远端用户 %u 加入，耗时 %d ms", conn_id, uid, elapsed_ms);
  if (auto *t = FindByConnId(conn_id)) t->OnUserJoined(conn_id, uid);
}
void __on_user_offline(connection_id_t conn_id, uint32_t uid, int reason) {
  LOGI("[conn-%u] 远端用户 %u 离线，原因 %d", conn_id, uid, reason);
  if (auto *t = FindByConnId(conn_id)) t->OnUserOffline(conn_id, uid, reason);
}
void __on_error(connection_id_t conn_id, int code, const char *msg) {
  if (auto *t = FindByConnId(conn_id)) t->OnError(conn_id, code, msg);
}
void __on_target_bitrate_changed(connection_id_t conn_id, uint32_t target_bps) {
  if (auto *t = FindByConnId(conn_id)) t->OnTargetBitrateChanged(conn_id, target_bps);
}
void __on_rtc_stats(connection_id_t conn_id, rtc_stats_t stats) {
  if (auto *t = FindByConnId(conn_id)) t->OnRtcStats(conn_id, stats);
}
void __on_key_frame_gen_req(connection_id_t conn_id, uint32_t uid, video_stream_type_e stream_type) {
  if (auto *t = FindByConnId(conn_id)) t->OnKeyFrameGenReq(conn_id, uid, stream_type);
}
void __on_audio_data(connection_id_t conn_id, uint32_t uid, uint16_t sent_ts,
                     const void *data_ptr, size_t data_len, const audio_frame_info_t *info_ptr) {
  if (auto *t = FindByConnId(conn_id))
    t->OnAudioData(conn_id, uid, sent_ts, data_ptr, data_len, info_ptr);
}
void __on_license_validation_failure(connection_id_t conn_id, int error) {
  if (auto *t = FindByConnId(conn_id)) t->OnLicenseValidationFailure(conn_id, error);
}
void __on_token_privilege_will_expire(connection_id_t conn_id, const char *token) {
  if (auto *t = FindByConnId(conn_id)) t->OnTokenPrivilegeWillExpire(conn_id, token);
}

// RTM 是进程级单例（agora_rtc_login_rtm 无 conn_id 参数），且回调无 user-data，
// 无法复用上面的 ConnMap。用一个静态指针指向"当前持有 RTM 会话的实例"
// （当前架构同时只有一个 AgoraTransport 实例，假设成立）。
std::atomic<AgoraTransport *> &RtmInstance() {
  static std::atomic<AgoraTransport *> inst{nullptr};
  return inst;
}

void __on_rtm_event(const char *rtm_uid, rtm_event_type_e event, rtm_err_code_e err) {
  if (auto *t = RtmInstance().load()) t->OnRtmEvent(rtm_uid, event, err);
}

void __on_rtm_data(const char *rtm_uid, const void *msg, size_t len) {
  if (auto *t = RtmInstance().load()) t->OnRtmData(rtm_uid, msg, len);
}

}  // namespace

AgoraTransport::AgoraTransport() = default;

AgoraTransport::~AgoraTransport() {
  Fini();
}

void AgoraTransport::RegisterConn() {
  std::lock_guard<std::mutex> lock(ConnMapMutex());
  ConnMap()[conn_id_] = this;
}

void AgoraTransport::UnregisterConn() {
  if (conn_id_ == CONNECTION_ID_INVALID) return;
  std::lock_guard<std::mutex> lock(ConnMapMutex());
  ConnMap().erase(conn_id_);
}

int AgoraTransport::Init(const TransportConfig &cfg, StreamTransportListener *listener) {
  if (inited_) {
    return 0;
  }
  listener_ = listener;

  auto &agora = *static_cast<AgoraCfg *>(cfg.backend_config);
  audio_sample_rate_ = cfg.audio.sample_rate;
  audio_channels_ = cfg.audio.channels;
  rtm_uid_ = agora.rtm_uid;      // RTM 遥控凭据；rtm_uid 空 → 不启 RTM（不影响视频）
  // Token 优先级：拆分字段 > 融合字段
  // RTM: rtm_token 非空则用它，否则 fallback 到 token（融合模式）
  rtm_token_ = agora.rtm_token.empty() ? agora.token : agora.rtm_token;

  if (agora.app_id.empty()) {
    LOGE("App ID 为空");
    return -1;
  }

  LOGI("AgoraTransport::Init app_id=%s channel=%s uid=%u",
       agora.app_id.c_str(), agora.channel.c_str(), agora.uid);

  agora_rtc_event_handler_t event_handler = {0};
  event_handler.on_join_channel_success = __on_join_channel_success;
  event_handler.on_reconnecting = __on_reconnecting;
  event_handler.on_connection_lost = __on_connection_lost;
  event_handler.on_rejoin_channel_success = __on_rejoin_channel_success;
  event_handler.on_user_joined = __on_user_joined;
  event_handler.on_user_offline = __on_user_offline;
  event_handler.on_error = __on_error;
  event_handler.on_target_bitrate_changed = __on_target_bitrate_changed;
  event_handler.on_rtc_stats = __on_rtc_stats;
  event_handler.on_key_frame_gen_req = __on_key_frame_gen_req;
  event_handler.on_audio_data = __on_audio_data;
  event_handler.on_license_validation_failure = __on_license_validation_failure;
  event_handler.on_token_privilege_will_expire = __on_token_privilege_will_expire;

  rtc_service_option_t service_opt = {0};
  service_opt.area_code = agora.area_code;
  service_opt.log_cfg.log_disable = false;
  // 将 LdLog 日志级别 (0=DEBUG..3=ERROR) 映射到 rtc_log_level_e (5=ERROR..8=DEBUG)
  static const rtc_log_level_e kRtcLevels[] = {
      RTC_LOG_DEBUG, RTC_LOG_INFO, RTC_LOG_WARNING, RTC_LOG_ERROR};
  int level_idx = std::max(0, std::min(cfg.log_level, 3));
  service_opt.log_cfg.log_level = kRtcLevels[level_idx];
  service_opt.log_cfg.log_path = agora.sdk_log_dir.c_str();
  service_opt.use_string_uid = false;
  // RTSA 商用授权码（试用期为空）。缺少有效授权时服务端会在短暂连接后踢出会话
  if (!agora.license.empty()) {
    snprintf(service_opt.license_value, sizeof(service_opt.license_value), "%s", agora.license.c_str());
  }

  int ret = agora_rtc_init(agora.app_id.c_str(), &event_handler, &service_opt);
  if (ret != 0) {
    LOGE("agora_rtc_init 失败: %d (%s)", ret, agora_rtc_err_2_str(ret));
    return -2;
  }

  ret = agora_rtc_create_connection(&conn_id_);
  if (ret != 0) {
    LOGE("agora_rtc_create_connection 失败: %d (%s)", ret, agora_rtc_err_2_str(ret));
    agora_rtc_fini();
    return -3;
  }
  RegisterConn();

  ret = agora_rtc_set_bwe_param(conn_id_, agora.bwe_min_bps, agora.bwe_max_bps, agora.bwe_start_bps);
  if (ret != 0) {
    LOGW("agora_rtc_set_bwe_param 失败: %d (%s)", ret, agora_rtc_err_2_str(ret));
  }

  ret = JoinChannel(agora);
  if (ret != 0) {
    UnregisterConn();
    agora_rtc_destroy_connection(conn_id_);
    conn_id_ = CONNECTION_ID_INVALID;
    agora_rtc_fini();
    return -4;
  }

  inited_ = true;
  return 0;
}

int AgoraTransport::JoinChannel(const AgoraCfg &agora) {
  rtc_channel_options_t options = {0};
  options.auto_subscribe_audio = true;   // 订阅 App 端音频用于喇叭播放
  options.auto_subscribe_video = true;
  // SDK 抖动缓冲 + 丢包隐藏（PLC），单向下行无 AEC，开启可显著改善弱网断音
  options.enable_audio_jitter_buffer = agora.audio_jitter_buffer;
  options.enable_audio_mixer = false;
  options.enable_audio_decode = agora.audio_decode;    // SDK 把 App 端 Opus 解码为 PCM
  options.enable_rdt = false;
  options.enable_lan_accelerate = agora.lan_accelerate;  // P2P/局域网直连开关(per-connection)。true+对端也开+同LAN+仅2人→P2P；否则回落 VOS(声网云通道)。state 见 on_rtc_stats。

  // 关键：音频编解码配置必须与 enable_audio_decode 自洽，否则 on_audio_data 不送数据。
  //   - 解码模式(decode=true)：显式启用 Opus 编解码器并给出 PCM 输出参数，
  //     SDK 才会把下行 Opus 解码为 PCM 经 on_audio_data 回调送出。
  //   - 透传模式(decode=false)：DISABLED，on_audio_data 送原始编码帧（仅诊断用）。
  // 设备端不发音频，启用 Opus 仅为激活接收解码路径（不调用 send_audio_data 即不发）。
  if (agora.audio_decode) {
    options.audio_codec_opt.audio_codec_type = AUDIO_CODEC_TYPE_OPUS;
    options.audio_codec_opt.pcm_sample_rate = audio_sample_rate_;
    options.audio_codec_opt.pcm_channel_num = audio_channels_;
  } else {
    options.audio_codec_opt.audio_codec_type = AUDIO_CODEC_DISABLED;
  }

  // RTC token 优先级：rtc_token（拆分模式）> token（融合模式）
  const char *rtc_token_ptr = nullptr;
  const char *token_src = "null";
  if (!agora.rtc_token.empty()) {
    rtc_token_ptr = agora.rtc_token.c_str();
    token_src = "rtc_token";
  } else if (!agora.token.empty()) {
    rtc_token_ptr = agora.token.c_str();
    token_src = "token";
  }
  LOGI("JoinChannel: channel=%s uid=%u token_src=%s token_len=%zu",
       agora.channel.c_str(), agora.uid, token_src,
       rtc_token_ptr ? strlen(rtc_token_ptr) : 0);
  int ret = agora_rtc_join_channel(conn_id_, agora.channel.c_str(), agora.uid, rtc_token_ptr, &options);
  if (ret != 0) {
    LOGE("agora_rtc_join_channel 失败: %d (%s)", ret, agora_rtc_err_2_str(ret));
    return -1;
  }
  LOGI("正在加入频道 %s，uid %u ...", agora.channel.c_str(), agora.uid);
  return 0;
}

void AgoraTransport::Fini() {
  if (!inited_) {
    return;
  }
  // 先退 RTM（依赖 rtc 未 fini），再 leave_channel
  if (rtm_logged_in_ || !rtm_uid_.empty()) {
    agora_rtc_logout_rtm();
    rtm_logged_in_ = false;
  }
  RtmInstance().store(nullptr);
  if (conn_id_ != CONNECTION_ID_INVALID) {
    agora_rtc_leave_channel(conn_id_);
    agora_rtc_destroy_connection(conn_id_);
    UnregisterConn();
    conn_id_ = CONNECTION_ID_INVALID;
  }
  agora_rtc_fini();
  joined_ = false; viewer_count_ = 0; notified_connected_ = false;
  inited_ = false;
}

bool AgoraTransport::IsConnected() const {
  // 有观看者才推流：频道已 join 且频道内有 viewer（对齐 P2P/KVS/自研，避免 join 频道后无 viewer 空推）
  return joined_.load() && viewer_count_.load() > 0;
}

void AgoraTransport::OnUserJoined(connection_id_t, uint32_t uid) {
  int n = viewer_count_.fetch_add(1) + 1;
  LOGI("[agora] 观看者加入 uid=%u，当前 %d 人", uid, n);
  UpdateNotify();
}
void AgoraTransport::OnUserOffline(connection_id_t, uint32_t uid, int reason) {
  int n = viewer_count_.load();
  if (n > 0) n = viewer_count_.fetch_sub(1) - 1;   // clamp >=0（防 SDK 异常多报 offline 致负）
  LOGI("[agora] 观看者离开 uid=%u reason=%d，当前 %d 人", uid, reason, n);
  UpdateNotify();
}
void AgoraTransport::UpdateNotify() {
  bool now = joined_.load() && viewer_count_.load() > 0;
  if (now == notified_connected_.exchange(now)) return;  // 边沿去抖（exchange 返回旧值）
  if (!listener_) return;
  if (now) listener_->OnConnected();
  else listener_->OnDisconnected();
}

int AgoraTransport::SendVideo(const VideoPacket &pkt) {
  if (!inited_ || conn_id_ == CONNECTION_ID_INVALID || !joined_.load()) {
    return -1;
  }

  video_frame_info_t info;
  memset(&info, 0, sizeof(info));
  info.data_type = VIDEO_DATA_TYPE_H264;
  info.frame_type = pkt.is_key_frame ? VIDEO_FRAME_KEY : VIDEO_FRAME_DELTA;
  info.frame_rate = static_cast<video_frame_rate_e>(pkt.fps);
  info.stream_type = VIDEO_STREAM_HIGH;
  info.rotation = VIDEO_ORIENTATION_0;

  int ret = agora_rtc_send_video_data(conn_id_, pkt.data, pkt.len, &info);
  if (ret != 0) {
    LOGW("agora_rtc_send_video_data 失败: %d (%s)", ret, agora_rtc_err_2_str(ret));
    return -2;
  }
  return 0;
}

void AgoraTransport::OnJoinChannelSuccess(connection_id_t conn_id, uint32_t uid, int elapsed_ms) {
  LOGI("[conn-%u] 加入频道成功，uid %u，耗时 %d ms", conn_id, uid, elapsed_ms);
  joined_ = true;
  LoginRtm();  // 启用 RTM 遥控通道（rtm_uid 空则内部跳过）
  UpdateNotify();  // join 时通常 viewer_count_=0 → 不 OnConnected；等 OnUserJoined
}

void AgoraTransport::OnReconnecting(connection_id_t conn_id) {
  LOGW("[conn-%u] 正在重连", conn_id);
  joined_ = false;   // 频道路由中断；viewer_count 保留，重连成功后 UpdateNotify 自动恢复
  UpdateNotify();    // 若有 viewer → 触发 OnDisconnected 停推
  if (listener_) listener_->OnReconnecting();
}

void AgoraTransport::OnConnectionLost(connection_id_t conn_id) {
  LOGW("[conn-%u] 连接丢失", conn_id);
  joined_ = false; viewer_count_ = 0;   // 完全断开：清 viewer，等重连后 SDK 重报
  UpdateNotify();  // → OnDisconnected
}

void AgoraTransport::OnRejoinChannelSuccess(connection_id_t conn_id, uint32_t uid, int elapsed_ms) {
  LOGI("[conn-%u] 重连成功，uid %u，耗时 %d ms", conn_id, uid, elapsed_ms);
  joined_ = true;
  LoginRtm();  // RTM 可能随 RTC 断开被踢，重连后重新 login
  UpdateNotify();  // 若 viewer_count_>0（重连前在线 viewer）→ OnConnected 恢复推流
}

void AgoraTransport::OnError(connection_id_t conn_id, int code, const char *msg) {
  LOGE("[conn-%u] 声网错误 %d: %s", conn_id, code, msg ? msg : "");
  // if (listener_) listener_->OnError(code, msg ? msg : "");
  // if (code == ERR_INVALID_APP_ID || code == ERR_INVALID_TOKEN || code == ERR_TOKEN_EXPIRED) {
  //   joined_ = false; viewer_count_ = 0;
  //   UpdateNotify();  // → OnDisconnected
  // }
}

void AgoraTransport::OnTargetBitrateChanged(connection_id_t conn_id, uint32_t target_bps) {
  LOGI("[conn-%u] 目标码率变更为 %u kbps", conn_id, target_bps / 1000);
  if (listener_) listener_->OnTargetBitrateChanged(static_cast<int>(target_bps));
}

void AgoraTransport::OnRtcStats(connection_id_t conn_id, rtc_stats_t stats) {
  // 每 ~2s 一次。性能基准测试时取 10s 窗口内若干行的 tx_video_kbitrate / lastmile_delay 平均。
  // lan_accelerate_state：true=P2P 直连(局域网近路)，false=VOS(声网云通道)。
  // P2P 成立条件：appid 后台已开通 P2P + 本连接 enable_lan_accelerate=true + 对端也开 + 同 LAN + 频道仅 2 人。
  LOGI("[conn-%u] rtc_stats: tx_video=%u kbps tx_audio=%u kbps rx_video=%u rx_audio=%u "
       "lastmile=%u ms users=%u 链路=%s",
       conn_id, stats.tx_video_kbitrate, stats.tx_audio_kbitrate, stats.rx_video_kbitrate,
       stats.rx_audio_kbitrate, stats.lastmile_delay, stats.user_count,
       stats.lan_accelerate_state ? "P2P" : "VOS");
}

void AgoraTransport::OnKeyFrameGenReq(connection_id_t conn_id, uint32_t uid,
                                      video_stream_type_e stream_type) {
  (void)uid;
  (void)stream_type;
  LOGI("[conn-%u] 请求关键帧", conn_id);
  if (listener_) listener_->OnRequestKeyFrame();
}

void AgoraTransport::OnAudioData(connection_id_t conn_id, uint32_t uid, uint16_t sent_ts,
                                 const void *data, size_t len, const audio_frame_info_t *info) {
  (void)sent_ts;
  if (info == nullptr) {
    return;
  }

  // 诊断：回调触发但格式非 PCM（解码未生效/格式不符）→ 单独计数并告警，
  // 便于区分"回调没触发"与"回调触发但被静默丢弃"两种故障。
  if (info->data_type != AUDIO_DATA_TYPE_PCM) {
    if (non_pcm_count_ == 0) {
      LOGW("[conn-%u] 收到非 PCM 音频帧 uid=%u data_type=%d len=%zu，已丢弃"
           "（请确认 enable_audio_decode 已开启且 App 端为 Opus）",
           conn_id, uid, static_cast<int>(info->data_type), len);
    }
    non_pcm_count_++;
    if (non_pcm_count_ % 500 == 0) {
      LOGW("[conn-%u] 非 PCM 音频累计 %lu 帧（持续丢弃）", conn_id,
           static_cast<unsigned long>(non_pcm_count_));
    }
    return;
  }
  if (!listener_) {
    return;
  }

  // SDK 回调线程：只做非阻塞转发，绝不在此直接写声卡（由上层 Listener 入队）
  AudioFrame frame;
  frame.pcm = static_cast<const int16_t *>(data);
  frame.sample_count = len / 2;
  frame.sample_rate = audio_sample_rate_;
  frame.channels = audio_channels_;
  listener_->OnDownstreamAudio(frame);

  if (audio_frame_count_ == 0) {
    LOGI("[conn-%u] 收到 App 端音频首帧 uid=%u len=%zu", conn_id, uid, len);
  }
  audio_frame_count_++;
  if (audio_frame_count_ % 1000 == 0) {
    LOGI("[conn-%u] 音频累计 %lu 帧 uid=%u", conn_id,
         static_cast<unsigned long>(audio_frame_count_), uid);
  }
}

void AgoraTransport::OnLicenseValidationFailure(connection_id_t conn_id, int error) {
  const char *reason = "未知";
  switch (error) {
    case ERR_LICENSE_INVALID:         reason = "1=License 无效（未激活/未绑定此 app_id/格式错）"; break;
    case ERR_LICENSE_EXPIRE:          reason = "2=License 已过期"; break;
    case ERR_LICENSE_MINUTES_EXCEED:  reason = "3=超出 License 分钟数额度"; break;
    case ERR_LICENSE_LIMITED_PERIOD:  reason = "4=License 处于受限时段"; break;
    case ERR_LICENSE_DIFF_DEVICES:    reason = "5=同一 License 被多设备同时使用"; break;
    case ERR_LICENSE_INTERNAL:        reason = "99=License 内部错误"; break;
    default: break;
  }
  LOGE("[conn-%u] License 校验失败: %s", conn_id, reason);
  if (listener_) listener_->OnError(error, std::string("License 校验失败: ") + reason);
}

int AgoraTransport::UpdateToken(const std::string &new_token) {
  if (!inited_ || conn_id_ == CONNECTION_ID_INVALID) {
    LOGE("UpdateToken: 连接未初始化");
    return -1;
  }
  if (new_token.empty()) {
    LOGE("UpdateToken: token 为空");
    return -2;
  }
  int ret = agora_rtc_renew_token(conn_id_, new_token.c_str());
  if (ret != 0) {
    LOGE("agora_rtc_renew_token 失败: %d (%s)", ret, agora_rtc_err_2_str(ret));
    return -3;
  }
  LOGI("[conn-%u] token 已静默续期成功 (len=%zu)", conn_id_, new_token.size());
  return 0;
}

void AgoraTransport::OnTokenPrivilegeWillExpire(connection_id_t conn_id, const char *token) {
  (void)token;  // SDK 传回的是即将过期的旧 token，上层应从配置/服务端获取新 token
  LOGI("[conn-%u] token 即将过期（~30s），通知上层静默续期", conn_id);
  if (listener_) listener_->OnTokenPrivilegeWillExpire();
}

void AgoraTransport::LoginRtm() {
  // 未配置 rtm_uid → 不启跨网遥控（视频/对讲不受影响）
  if (rtm_uid_.empty()) {
    return;
  }
  rtm_handler_ = {};
  rtm_handler_.on_rtm_event = __on_rtm_event;
  rtm_handler_.on_rtm_data = __on_rtm_data;
  RtmInstance().store(this);
  rtm_logged_in_ = false;
  const char *tok = rtm_token_.empty() ? nullptr : rtm_token_.c_str();
  int ret = agora_rtc_login_rtm(rtm_uid_.c_str(), tok, &rtm_handler_);
  LOGI("[Agora] login_rtm ret=%d uid=%s（异步，等 OnRtmEvent LOGIN）", ret, rtm_uid_.c_str());
}

void AgoraTransport::OnRtmEvent(const char *rtm_uid, rtm_event_type_e event, rtm_err_code_e err) {
  (void)rtm_uid;
  if (event == RTM_EVENT_TYPE_LOGIN) {
    rtm_logged_in_ = (err == ERR_RTM_OK);
    LOGI("[Agora] RTM login %s err=%d", rtm_logged_in_ ? "OK" : "FAIL", err);
  } else {
    // KICKOFF / EXIT：RTM 会话失效，需等下次 LoginRtm（由 RTC 重连触发）
    rtm_logged_in_ = false;
    LOGW("[Agora] RTM event=%d err=%d（遥控通道暂不可用）", event, err);
  }
}

void AgoraTransport::OnRtmData(const char *rtm_uid, const void *msg, size_t len) {
  (void)rtm_uid;
  // 红线：仅透传 UTF-8 字符串给中立层，不含任何业务语义（与 DataChannel 路径一致），
  // 语义解析（vel/home/exit → EventBus）由 PipelineTransportListener::OnControlMessage 完成。
  if (listener_ && msg && len > 0) {
    listener_->OnControlMessage(std::string(static_cast<const char *>(msg), len));
  }
}

// 静态初始化期自注册到传输后端注册表。
// CMake 的 ENABLE_TRANSPORT_AGORA=ON 时本 TU 被链接，注册随之生效。
namespace {
// [[maybe_unused]]：该变量仅在静态初始化期产生副作用（注册），之后不被引用，
// 自注册：新建 TransportBackend 结构体，一行完成注册。
// 新增 Agora 后端无需改任何其他文件。
static const remote_stream::TransportBackend kAgoraBackend{
    "agora",
    [] { return std::unique_ptr<remote_stream::StreamTransport>(std::make_unique<AgoraTransport>()); },
    [] { return std::unique_ptr<remote_stream::ICredentialProvider>(std::make_unique<NullCredentialProvider>()); },
    [] { return std::unique_ptr<remote_stream::IControlChannel>(std::make_unique<RtmControlChannel>()); },
    [](const YAML::Node &yaml, void *out) {
      AgoraConfigParser::Parse(yaml, *static_cast<AgoraCfg *>(out));
    },
    "agora-rtc-sdk",
    nullptr,
};
static const bool kAgoraTransportRegistered = [] {
  RegisterTransport("agora", []() -> std::unique_ptr<StreamTransport> {
    return std::make_unique<AgoraTransport>();
  });
  return true;
}();
static const bool kAgoraRegistered = [] {
  remote_stream::RegisterBackend(kAgoraBackend); return true;
}();
}  // namespace

}  // namespace remote_stream
