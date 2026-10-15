/**
 * @file minijson.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 极简 JSON 解析 + 字符串转义。仅服务于 CloudSignaler 的信令报文
 *        (join/offer/answer/candidate/bye)。
 *
 *        为什么自己写而不用 nlohmann/json：开发机/设备机无可靠外网拉取，
 *        且本仓库风格倾向零新依赖（LocalHttpSignaler 即手写 HTTP）。
 *        报文小且结构固定，一个紧凑的递归下降解析器足够，且能正确处理
 *        嵌套对象（服务端 Message 要求 sdp/candidate 为对象，见
 *        signal_server/internal/signaling/messages.go）与 SDP 里的 \r\n 转义。
 *
 *        Value 用 shared_ptr 间接持有子节点，规避「std::map/vector 以未完成类型
 *        为值类型」的未定义行为。
 * @version 0.1
 * @date 2026-07-11
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace remote_stream {
    namespace minijson {

        struct Value;
        using ValuePtr = std::shared_ptr<Value>;

        // JSON 值。obj 用 vector<pair> 保序、按 key 线性查找（信令报文很小，无需 map 排序）。
        struct Value {
            enum Type { Null,
                        Bool,
                        Num,
                        Str,
                        Arr,
                        Obj } type{Null};
            bool b{false};
            double num{0.0};
            std::string str;
            std::vector<ValuePtr> arr;
            std::vector<std::pair<std::string, ValuePtr>> obj;
        };

        // JSON 字符串转义（序列化用）。处理反斜杠/引号/控制字符。
        inline std::string Escape(const std::string &s) {
            std::string out;
            out.reserve(s.size() + 8);
            for (unsigned char c : s) {
                switch (c) {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                default:
                    if (c < 0x20) {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    } else {
                        out += static_cast<char>(c);
                    }
                }
            }
            return out;
        }

        // 解析器。游标式递归下降；解析失败返回 nullptr。
        class Parser {
        public:
            explicit Parser(const std::string &t) : t_(t) {}

            ValuePtr Parse() {
                SkipWs();
                auto v = ParseValue();
                SkipWs();
                return v; // 末尾多余字符容忍（不报错）
            }

        private:
            const std::string &t_;
            size_t i_{0};

            void SkipWs() {
                while (i_ < t_.size() &&
                       (t_[i_] == ' ' || t_[i_] == '\t' || t_[i_] == '\n' || t_[i_] == '\r'))
                    ++i_;
            }

            ValuePtr ParseValue() {
                if (i_ >= t_.size()) return nullptr;
                SkipWs();
                char c = t_[i_];
                if (c == '"') return ParseString();
                if (c == '{') return ParseObject();
                if (c == '[') return ParseArray();
                if (c == 't' || c == 'f') return ParseBool();
                if (c == 'n') return ParseNull();
                if (c == '-' || (c >= '0' && c <= '9')) return ParseNumber();
                return nullptr;
            }

            ValuePtr ParseString() {
                auto v = std::make_shared<Value>();
                v->type = Value::Str;
                ++i_; // 跳过开引号
                std::string out;
                while (i_ < t_.size() && t_[i_] != '"') {
                    char c = t_[i_++];
                    if (c != '\\') {
                        out += c;
                        continue;
                    }
                    if (i_ >= t_.size()) return nullptr;
                    char e = t_[i_++];
                    switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'u': {
                        if (i_ + 4 > t_.size()) return nullptr;
                        unsigned cp = 0;
                        for (int k = 0; k < 4; ++k) {
                            cp <<= 4;
                            char h = t_[i_++];
                            if (h >= '0' && h <= '9')
                                cp |= h - '0';
                            else if (h >= 'a' && h <= 'f')
                                cp |= h - 'a' + 10;
                            else if (h >= 'A' && h <= 'F')
                                cp |= h - 'A' + 10;
                            else
                                return nullptr;
                        }
                        // 只处理 BMP 基本面；代理对按两 char 落地（足够 SDP/文本场景）。
                        if (cp < 0x80)
                            out += static_cast<char>(cp);
                        else if (cp < 0x800) {
                            out += static_cast<char>(0xC0 | (cp >> 6));
                            out += static_cast<char>(0x80 | (cp & 0x3F));
                        } else {
                            out += static_cast<char>(0xE0 | (cp >> 12));
                            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                            out += static_cast<char>(0x80 | (cp & 0x3F));
                        }
                        break;
                    }
                    default: return nullptr;
                    }
                }
                if (i_ >= t_.size()) return nullptr; // 未闭合
                ++i_;                                // 跳过闭引号
                v->str = std::move(out);
                return v;
            }

            ValuePtr ParseObject() {
                auto v = std::make_shared<Value>();
                v->type = Value::Obj;
                ++i_; // {
                SkipWs();
                if (i_ < t_.size() && t_[i_] == '}') {
                    ++i_;
                    return v;
                }
                while (i_ < t_.size()) {
                    SkipWs();
                    if (i_ >= t_.size() || t_[i_] != '"') return nullptr;
                    auto key = ParseString();
                    if (!key) return nullptr;
                    SkipWs();
                    if (i_ >= t_.size() || t_[i_] != ':') return nullptr;
                    ++i_;
                    auto val = ParseValue();
                    if (!val) return nullptr;
                    v->obj.emplace_back(key->str, val);
                    SkipWs();
                    if (i_ >= t_.size()) return nullptr;
                    if (t_[i_] == ',') {
                        ++i_;
                        continue;
                    }
                    if (t_[i_] == '}') {
                        ++i_;
                        return v;
                    }
                    return nullptr;
                }
                return nullptr;
            }

            ValuePtr ParseArray() {
                auto v = std::make_shared<Value>();
                v->type = Value::Arr;
                ++i_; // [
                SkipWs();
                if (i_ < t_.size() && t_[i_] == ']') {
                    ++i_;
                    return v;
                }
                while (i_ < t_.size()) {
                    auto item = ParseValue();
                    if (!item) return nullptr;
                    v->arr.push_back(item);
                    SkipWs();
                    if (i_ >= t_.size()) return nullptr;
                    if (t_[i_] == ',') {
                        ++i_;
                        continue;
                    }
                    if (t_[i_] == ']') {
                        ++i_;
                        return v;
                    }
                    return nullptr;
                }
                return nullptr;
            }

            ValuePtr ParseBool() {
                if (t_.compare(i_, 4, "true") == 0) {
                    i_ += 4;
                    auto v = std::make_shared<Value>();
                    v->type = Value::Bool;
                    v->b = true;
                    return v;
                }
                if (t_.compare(i_, 5, "false") == 0) {
                    i_ += 5;
                    auto v = std::make_shared<Value>();
                    v->type = Value::Bool;
                    v->b = false;
                    return v;
                }
                return nullptr;
            }

            ValuePtr ParseNull() {
                if (t_.compare(i_, 4, "null") == 0) {
                    i_ += 4;
                    return std::make_shared<Value>();
                }
                return nullptr;
            }

            ValuePtr ParseNumber() {
                size_t start = i_;
                if (i_ < t_.size() && t_[i_] == '-') ++i_;
                while (i_ < t_.size() && ((t_[i_] >= '0' && t_[i_] <= '9') || t_[i_] == '.' ||
                                          t_[i_] == 'e' || t_[i_] == 'E' || t_[i_] == '+' || t_[i_] == '-'))
                    ++i_;
                auto v = std::make_shared<Value>();
                v->type = Value::Num;
                v->num = std::stod(t_.substr(start, i_ - start));
                return v;
            }
        };

        // 顶层解析入口。
        inline ValuePtr Parse(const std::string &text) {
            Parser p(text);
            return p.Parse();
        }

        // 在对象里按键查值（线性，报文小）。非对象或未找到返回 nullptr。
        inline const Value *Find(const Value &obj, const std::string &key) {
            if (obj.type != Value::Obj) return nullptr;
            for (const auto &kv : obj.obj) {
                if (kv.first == key) return kv.second.get();
            }
            return nullptr;
        }

        // 取字符串值：字符串原样；数字转十进制字符串（sdpMid 有时是数字）。其它返回空。
        inline std::string AsString(const Value *v) {
            if (!v) return "";
            if (v->type == Value::Str) return v->str;
            if (v->type == Value::Num) {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%g", v->num);
                return buf;
            }
            return "";
        }

    } // namespace minijson
} // namespace remote_stream
