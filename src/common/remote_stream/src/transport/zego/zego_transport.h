/**
 * @file zego_transport.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 即构 Zego ExpressVideo SDK 传输后端。实现厂商中立的 StreamTransport 接口：
 *        负责引擎创建、登录房间、推流与编码帧注入；下行音频 / 码控 / 关键帧请求 /
 *        遥控消息经 StreamTransportListener 回调上层。
 *
 *        与 Agora（C 接口回调无 user-data，需 conn_id 映射）不同，Zego 是 C++ 接口，
 *        IZegoEventHandler 等回调对象携带 this 语义（std::shared_ptr 持有），
 *        无需全局映射表。引擎是进程级单例（createEngine/destroyEngine），
 *        Init/Fini 用静态互斥串行化，避免多实例（如热切换瞬间）竞争。
 *
 *        所有 ZEGO::EXPRESS 符号仅存在于本文件与 .cpp 内，不泄漏到
 *        include/stream_transport.h 接口（守红线）。
 * @version 0.1
 * @date 2026-08-15
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Zego 内部头文件为 C++03 风格 strncpy（bound == dest size），触发 -Wstringop-truncation；
// 仓库全局 -Wall -Werror，第三方头文件问题由包含点局部关告警解决（不改厂商头文件）。
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-truncation"
#endif
#include "ZegoExpressSDK.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#include "stream_transport.h"
#include "transport_config.h" // ZegoCfg（头文件自包含）

namespace remote_stream {

    class ZegoTransport : public StreamTransport {
    public:
        ZegoTransport();
        ~ZegoTransport() override;

        int Init(const TransportConfig &cfg, StreamTransportListener *listener) override;
        void Fini() override;
        bool IsConnected() const override;
        int SendVideo(const VideoPacket &pkt) override;
        int UpdateToken(const std::string &new_token) override; // 静默续期（logoutRoom + 重登）

        // ── Zego 回调入口（EventHandlerImpl 在 SDK 线程触发后分发到这里）──
        // 全部约定：只置原子量 / 转发 listener，绝不做阻塞操作。
        void OnRoomStateChanged(ZEGO::EXPRESS::ZegoRoomStateChangedReason reason,
                                int error_code, const std::string &extended_data);
        void OnRoomStreamUpdate(ZEGO::EXPRESS::ZegoUpdateType update_type,
                                const std::vector<ZEGO::EXPRESS::ZegoStream> &stream_list);
        void OnRoomOnlineUserCount(int count);
        void OnPublisherStateUpdate(ZEGO::EXPRESS::ZegoPublisherState state,
                                    int error_code, const std::string &extended_data);
        void OnPublisherQualityUpdate(const ZEGO::EXPRESS::ZegoPublishStreamQuality &quality);
        void OnRoomTokenWillExpire(int remain_time_second);
        void OnIMBroadcastMessage(
            const std::vector<ZEGO::EXPRESS::ZegoBroadcastMessageInfo> &message_list);
        void OnIMCustomCommand(const std::string &command);
        // 观众入房信令 {"type":"viewer_join"}：实时触发按需推流（不等人数周期广播），
        // 命中返回 true（已消费，不透传控制通道）。
        bool HandleViewerJoinSignal(const std::string &msg);
        void OnPlayerAudioData(const unsigned char *data, unsigned int data_length,
                               const ZEGO::EXPRESS::ZegoAudioFrameParam &param,
                               const std::string &stream_id);
        void OnCaptureStart();
        void OnCaptureStop();
        void OnEncodedDataTrafficControl(
            const ZEGO::EXPRESS::ZegoTrafficControlInfo &info);
        void OnRequestKeyFrame();
        void OnEngineStateUpdate(ZEGO::EXPRESS::ZegoEngineState state);
        void OnDebugError(int error_code, const std::string &func_name,
                          const std::string &info);

    private:
        // Zego 回调实现类（定义在 .cpp，避免 SDK 类型铺进头文件公共区）
        class EventHandlerImpl;
        class CaptureHandlerImpl;
        class AudioHandlerImpl;

        int CreateEngine(const ZegoCfg &zego);
        int InitLocked(const TransportConfig &cfg, StreamTransportListener *listener);
        void FiniLocked();
        void LoginRoom(const std::string &token);
        void StartPublish();
        void ScheduleStopPublish(int64_t delay_ms); // 无观众延时停推（去抖），省 ZEGO 计费时长
        void UpdateNotify();                        // 据 已连房 && 推流中 && 有观众 边沿触发 OnConnected/OnDisconnected

        // 编码帧注入：关键帧缺 SPS/PPS 时用缓存拼接（首帧必须 SPS+PPS+I 合一）
        void PrepareKeyFrame(const VideoPacket &pkt, const uint8_t **data, size_t *len);

        // 登录看门狗：SDK 静默挂起（登录后 30s 无任何房间回调、未连房）时兜底
        // OnError + 重建引擎（真实案例：SDK 状态缓存污染后登录不发连接、不回调、不报错，
        // 上层永远无感知）。含回调的正常失败（LOGIN_FAILED）会刷新计时，不触发重建。
        void WatchdogLoop();
        void RebuildEngine();

        std::shared_ptr<EventHandlerImpl> event_handler_;
        std::shared_ptr<CaptureHandlerImpl> capture_handler_;
        std::shared_ptr<AudioHandlerImpl> audio_handler_;
        // 引擎指针与其保护锁放同一 shared_ptr 槽：异步推流线程（StartPublish）与
        // 看门狗重建（destroyEngine）都可能晚于 transport 析构仍在运行，捕获槽即可
        // 安全访问。锁序：EngineMutex → login_mutex_ → slot.m。
        struct EngineSlot {
            std::mutex m;
            ZEGO::EXPRESS::IZegoExpressEngine *engine{nullptr};
        };
        std::shared_ptr<EngineSlot> engine_slot_ = std::make_shared<EngineSlot>();
        // 编码帧注入配置：SDK 可能持有指针，须成员持有到引擎销毁（栈变量悬垂 → 异常）。
        ZEGO::EXPRESS::ZegoCustomVideoCaptureConfig capture_cfg_;
        // Init 配置副本：看门狗重建引擎时复用。backend_config 指向宿主 AppConfig 的
        // 专属配置块（会话期对象稳定，热加载就地更新字段），重建可读到最新值。
        TransportConfig cfg_;

        // 看门狗状态（原子：看门狗线程写 / Fini 与 Init 读写）
        std::thread watchdog_;
        std::atomic<bool> watchdog_stop_{false};
        std::atomic<int64_t> login_ts_ms_{0};     // 最近一次发起登录的时间戳
        std::atomic<int64_t> last_room_cb_ms_{0}; // 最近一次收到房间回调的时间戳
        // 按需停推去抖：0=无挂起计划；>0=计划停推的绝对时间戳（观众回归置 0 取消）。
        std::atomic<int64_t> stop_publish_ts_ms_{0};

        // 配置副本（SDK 回调线程只读，Init 后不再变；token_ 由 login_mutex_ 保护）
        std::string app_id_;
        std::string room_id_;
        std::string stream_id_;
        std::string user_id_;
        std::string token_;
        std::string sdk_log_dir_;
        int video_width_{0};
        int video_height_{0};
        bool audio_enable_{false};
        int audio_sample_rate_{48000};

        std::mutex login_mutex_; // 保护 token_ / loginRoom 串行（Init 线程与 UpdateToken 调用线程）

        // 状态（原子，SDK 回调线程写 / pipeline 线程读）
        std::atomic<bool> inited_{false};
        std::atomic<bool> room_connected_{false};
        std::atomic<bool> publishing_{false};
        std::atomic<bool> capture_started_{false};    // onStart 到达前不可 SendVideo
        std::atomic<int> online_user_count_{0};       // 房间总人数（含自己）；viewer = count - 1
        std::atomic<bool> viewer_seen_{false};        // 观看端 viewer_join 信令已收（人数广播到达前提前满足"有观众"）
        std::atomic<bool> notified_connected_{false}; // 上次通知 listener 的连接态（边沿去抖）

        StreamTransportListener *listener_{nullptr};

        // 发送侧（仅 pipeline 线程访问）：SPS/PPS 缓存 + 拼接缓冲
        std::vector<uint8_t> sps_pps_;
        std::vector<uint8_t> send_scratch_;
        uint64_t audio_frame_count_{0};
        uint64_t video_frame_count_{0}; // 首帧时间戳日志（首连耗时基线）
    };

} // namespace remote_stream
