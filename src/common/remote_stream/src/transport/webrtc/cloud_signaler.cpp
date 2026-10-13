/**
 * @file cloud_signaler.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 云端 WebSocket 信令客户端（设备侧）。连 wss://signal.<domain>/ws，
 *        以 device_id 为房间号登记为 device 角色；接收 viewer 的 offer / trickle
 *        candidate，回送 answer。
 *
 *        报文契约（由服务端 Message 结构体锁定，见
 *        signal_server/internal/signaling/messages.go + client.go 的严格 unmarshal）：
 *          sdp       = { "type": "offer|answer", "sdp": "<SDP 正文>" }   // 嵌套对象
 *          candidate = { "candidate": "<cand 行>", "sdpMid": "<mid>", ... } // 嵌套对象
 *        字符串形态的 sdp/candidate 会被服务端 json.Unmarshal 丢弃，故必须用对象收发。
 *
 *        JSON 解析/转义见 minijson.h（SDP 里的 \r\n 必须正确转义/反转义）。
 * @version 0.1
 * @date 2026-07-11
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "cloud_signaler.h"

#include <rtc/rtc.hpp>
#include <rtc/websocket.hpp>

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "json_util.h"
#include "ld_log.h"

namespace remote_stream {

    static const char *kTag = "CloudSignaler";

    // 用 minijson 拼一条 join 帧。device_id/token 走 Escape，防止注入/非法 JSON。
    static std::string BuildJoin(const std::string &device_id, const std::string &token) {
        std::string j = "{\"type\":\"join\",\"device_id\":\"" +
                        minijson::Escape(device_id) + "\",\"role\":\"device\"";
        if (!token.empty()) j += ",\"token\":\"" + minijson::Escape(token) + "\"";
        j += "}";
        return j;
    }

    class CloudSignaler::Impl {
    public:
        WebRtcCfg cfg;
        Callbacks cb;
        std::shared_ptr<rtc::WebSocket> ws;
        std::string device_id;
        std::string peer_id; // 最近一次 offer 的发送者(from)，回 answer/bye 时作 to
        std::mutex send_mutex;
        std::atomic<bool> stopping{false};
        std::atomic<bool> ws_connected{false};
        std::thread reconnect_thread;
        std::atomic<int> reconnect_delay_ms{1000};

        int Connect() {
            if (cfg.signaling_url.empty()) {
                LOGE("[%s] signaling_url is empty", kTag);
                return -1;
            }
            if (cfg.device_id.empty()) {
                LOGE("[%s] device_id is empty", kTag);
                return -2;
            }
            device_id = cfg.device_id;

            rtc::WebSocket::Configuration ws_cfg;
            ws_cfg.disableTlsVerification = false;
            // mr527 等嵌入式设备没有系统 CA 包，显式指定 CA 证书文件。
            // 与 KVS 共用同一证书，由管理员部署到 /etc/ssl/certs/。
            ws_cfg.caCertificatePemFile = "/etc/ssl/certs/Amazon_Root_CA_1.pem";
            ws = std::make_shared<rtc::WebSocket>(ws_cfg);

            ws->onOpen([this]() {
                if (stopping.load()) return;
                LOGI("[%s] WS connected to %s", kTag, cfg.signaling_url.c_str());
                ws_connected.store(true);
                reconnect_delay_ms.store(1000);
                SendJson(BuildJoin(device_id, cfg.token));
                if (cb.on_connected) cb.on_connected();
            });

            ws->onClosed([this]() {
                if (stopping.load()) return;
                LOGI("[%s] WS closed", kTag);
                ws_connected.store(false);
                if (cb.on_disconnected) cb.on_disconnected();
                StartReconnect();
            });

            ws->onError([this](std::string error) {
                if (stopping.load()) return;
                LOGE("[%s] WS error: %s", kTag, error.c_str());
                ws_connected.store(false);
                if (cb.on_disconnected) cb.on_disconnected();
                StartReconnect();
            });

            ws->onMessage([this](rtc::message_variant msg) {
                if (stopping.load()) return;
                if (std::holds_alternative<rtc::string>(msg)) {
                    HandleMessage(std::get<rtc::string>(msg));
                }
            });

            try {
                ws->open(cfg.signaling_url);
            } catch (const std::exception &e) {
                LOGE("[%s] WS open failed: %s", kTag, e.what());
                return -3;
            }
            return 0;
        }

        void StartReconnect() {
            if (stopping.load()) return;
            if (reconnect_thread.joinable()) return;
            reconnect_thread = std::thread([this]() {
                while (!stopping.load()) {
                    int delay = reconnect_delay_ms.load();
                    LOGI("[%s] reconnecting in %d ms...", kTag, delay);
                    for (int i = 0; i < delay / 100 && !stopping.load(); ++i) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    }
                    if (stopping.load()) break;
                    LOGI("[%s] reconnecting to %s", kTag, cfg.signaling_url.c_str());
                    if (ws) {
                        try {
                            ws->resetCallbacks();
                            ws->close();
                        } catch (...) {
                        }
                        ws.reset();
                    }
                    if (Connect() == 0) {
                        LOGI("[%s] reconnect initiated", kTag);
                        break;
                    }
                    int next = delay * 2;
                    if (next > 30000) next = 30000;
                    reconnect_delay_ms.store(next);
                }
            });
        }

        // 用 minijson 解析一帧。offer/candidate 均按嵌套对象取值；非法帧忽略。
        void HandleMessage(const std::string &msg) {
            auto root = minijson::Parse(msg);
            if (!root || root->type != minijson::Value::Obj) {
                LOGW("[%s] drop non-object frame", kTag);
                return;
            }
            std::string type = minijson::AsString(minijson::Find(*root, "type"));
            std::string from = minijson::AsString(minijson::Find(*root, "from"));

            if (type == "offer") {
                // sdp = { "type":"offer", "sdp":"<正文>" } → 取嵌套 sdp.sdp
                const auto *sdp_obj = minijson::Find(*root, "sdp");
                std::string sdp = minijson::AsString(sdp_obj ? minijson::Find(*sdp_obj, "sdp") : nullptr);
                if (sdp.empty()) {
                    LOGW("[%s] offer without sdp.sdp, drop", kTag);
                    return;
                }
                peer_id = from; // 记下对端，回 answer/bye 用
                LOGI("[%s] received offer, sdp_len=%zu peer=%s", kTag, sdp.size(), from.c_str());
                if (cb.on_offer) cb.on_offer(sdp, from);
            } else if (type == "candidate") {
                // candidate = { "candidate":"<cand 行>", "sdpMid":"<mid>", ... }
                const auto *cand_obj = minijson::Find(*root, "candidate");
                std::string cand =
                    minijson::AsString(cand_obj ? minijson::Find(*cand_obj, "candidate") : nullptr);
                std::string mid =
                    minijson::AsString(cand_obj ? minijson::Find(*cand_obj, "sdpMid") : nullptr);
                if (mid.empty()) mid = "0";
                if (cand.empty()) {
                    LOGW("[%s] candidate without candidate field, drop", kTag);
                    return;
                }
                if (from.empty()) from = peer_id;
                LOGI("[%s] received candidate, mid=%s peer=%s", kTag, mid.c_str(), from.c_str());
                if (cb.on_candidate) cb.on_candidate(cand, mid);
            } else if (type == "bye") {
                LOGI("[%s] received bye from peer %s", kTag, from.c_str());
                if (cb.on_disconnected) cb.on_disconnected();
            }
        }

        bool SendJson(const std::string &json) {
            std::lock_guard<std::mutex> lock(send_mutex);
            if (!ws || !ws->isOpen()) return false;
            try {
                ws->send(json);
            } catch (const std::exception &e) {
                LOGE("[%s] WS send failed: %s", kTag, e.what());
                return false;
            }
            return true;
        }

        void Cleanup() {
            stopping.store(true);
            if (ws) {
                try {
                    ws->resetCallbacks();
                    ws->close();
                } catch (...) {
                }
                ws.reset();
            }
            if (reconnect_thread.joinable()) {
                reconnect_thread.join();
            }
        }
    };

    CloudSignaler::CloudSignaler() = default;
    CloudSignaler::~CloudSignaler() { Stop(); }

    int CloudSignaler::Start(const WebRtcCfg &cfg, Callbacks cb) {
        if (impl_) return 0;
        impl_ = std::make_unique<Impl>();
        impl_->cfg = cfg;
        impl_->cb = std::move(cb);
        int ret = impl_->Connect();
        if (ret != 0) {
            LOGE("[%s] Connect failed: %d", kTag, ret);
            impl_.reset();
            return ret;
        }
        LOGI("[%s] Start OK, connecting to %s", kTag, cfg.signaling_url.c_str());
        return 0;
    }

    void CloudSignaler::Stop() {
        if (!impl_) return;
        impl_->Cleanup();
        impl_.reset();
        LOGI("[%s] Stop OK", kTag);
    }

    // answer 必须把 SDP 包成嵌套对象 {"type":"answer","sdp":{...}}，否则被服务端丢弃。
    // to 取最近 offer 的 from(peer_id)；device_id/from 走 Escape，SDP 走 Escape（含 \r\n）。
    int CloudSignaler::SendAnswer(const std::string &sdp) {
        if (!impl_) return -1;
        std::string to = impl_->peer_id;
        std::string json =
            "{\"type\":\"answer\",\"from\":\"" + minijson::Escape(impl_->device_id) +
            "\",\"to\":\"" + minijson::Escape(to) +
            "\",\"sdp\":{\"type\":\"answer\",\"sdp\":\"" + minijson::Escape(sdp) + "\"}}";
        return impl_->SendJson(json) ? 0 : -2;
    }

    int CloudSignaler::SendCandidate(const std::string &candidate, const std::string &mid) {
        if (!impl_) return -1;
        std::string to = impl_->peer_id;
        std::string m = mid.empty() ? "0" : mid;
        std::string json =
            "{\"type\":\"candidate\",\"from\":\"" + minijson::Escape(impl_->device_id) +
            "\",\"to\":\"" + minijson::Escape(to) +
            "\",\"candidate\":{\"candidate\":\"" + minijson::Escape(candidate) +
            "\",\"sdpMid\":\"" + minijson::Escape(m) + "\"}}";
        return impl_->SendJson(json) ? 0 : -2;
    }

    int CloudSignaler::SendBye() {
        if (!impl_) return -1;
        std::string to = impl_->peer_id;
        std::string json = "{\"type\":\"bye\",\"from\":\"" + minijson::Escape(impl_->device_id) +
                           "\",\"to\":\"" + minijson::Escape(to) + "\"}";
        return impl_->SendJson(json) ? 0 : -2;
    }

    bool CloudSignaler::IsConnected() const {
        return impl_ && impl_->ws_connected.load();
    }

} // namespace remote_stream
