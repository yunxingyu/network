/**
 * @file event_bus_control_sink.cpp
 * @brief EventBusControlSink 实现：vel/home/exit 解析 + 限幅 + EventBus 分发。
 *        ★ 业务语义全部归入此处，rs_core 的 pipeline 只透传原始字符串。
 */

#include "event_bus_control_sink.h"

#include <algorithm>
#include <string>

#include "event_bus.h"
#include "ld_log.h"

namespace remote_stream {

    // ── 轻量 JSON 解析（不依赖第三方库）───────────────────────────────────────

    namespace {

        std::string JsonStrVal(const std::string &json, const char *key) {
            std::string k = "\"" + std::string(key) + "\"";
            auto pos = json.find(k);
            if (pos == std::string::npos) return "";
            pos = json.find(':', pos + k.size());
            if (pos == std::string::npos) return "";
            // 跳过 : 和空白
            pos++;
            while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) pos++;
            if (pos >= json.size()) return "";
            // 字符串值
            if (json[pos] == '"') {
                pos++;
                auto end = json.find('"', pos);
                if (end == std::string::npos) return "";
                return json.substr(pos, end - pos);
            }
            // 数值
            auto end = pos;
            while (end < json.size() && (isdigit(json[end]) || json[end] == '-')) end++;
            return json.substr(pos, end - pos);
        }

        int JsonIntVal(const std::string &json, const char *key, int def = 0) {
            std::string s = JsonStrVal(json, key);
            if (s.empty()) return def;
            return std::stoi(s);
        }

    } // namespace

    EventBusControlSink::EventBusControlSink()
        : bus_(std::make_unique<::EventBus>()) {}

    EventBusControlSink::~EventBusControlSink() = default;

    void EventBusControlSink::OnRemoteCommand(const std::string &raw_json) {
        const std::string t = JsonStrVal(raw_json, "t");

        if (t == "vel") {
            int v = JsonIntVal(raw_json, "v", 0);
            int w = JsonIntVal(raw_json, "w", 0);
            v = std::max(-400, std::min(400, v)); // 线速度上限 0.4 m/s
            w = std::max(-800, std::min(800, w)); // 角速度上限
            std::string payload = "{\"speed_v\":" + std::to_string(v) +
                                  ",\"speed_w\":" + std::to_string(w) + "}";
            bus_->SendEvent(EV_REMOTE_CTRL_CMD, payload.c_str(),
                            static_cast<int32_t>(payload.size()));
        } else if (t == "home") {
            bus_->SendEvent(EV_START_FIND_CHARGE_CMD);
            int32_t r = bus_->SendEvent(EV_FIND_ROBOT);
            LOGI("[CtrlSink] home diag SendEvent(EV_FIND_ROBOT) ret=%d", r);
        } else if (t == "exit") {
            bus_->SendEvent(EV_STOP_REMOTE_CTRL_CMD);
        } else {
            LOGW("[CtrlSink] 未知控制消息: %s", raw_json.c_str());
        }
        LOGD("[CtrlSink] ctrl %s", raw_json.c_str());
    }

} // namespace remote_stream
