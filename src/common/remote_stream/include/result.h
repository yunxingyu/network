/**
 * @file result.h
 * @brief Result<T> — 替代 int 返回值的带错误信息结果类型。
 *        用法：Result<void> 用于无返回值函数，Result<T> 用于有返回值函数。
 */

#pragma once

#include <string>
#include <utility>

namespace remote_stream {

    /// 错误码常量
    enum class ErrorCode : int {
        OK = 0,
        // 通用
        NOT_INITIALIZED = -1,
        INVALID_ARGUMENT = -2,
        // 视频源
        NO_DATA = -1,              // Pop 无帧
        INVALID_FRAME = -2,        // 帧头/尺寸异常
        CAMERA_NOT_CAPTURING = -3, // 目标摄像头未采集
        GARBAGE_FRAME = -4,        // 垃圾帧
        PAYLOAD_TOO_SMALL = -5,    // 载荷不足
        // 编码器
        ENCODE_FAILED = -2,
        // 传输
        TRANSPORT_INIT_FAILED = -2,
        TRANSPORT_NOT_FOUND = -3,
    };

    /// 错误信息
    struct Error {
        int code{0};
        const char *msg{nullptr};

        bool ok() const { return code == 0; }
    };

    /// Result<void> 特化：无返回值
    template <>
    class Result<void> {
    public:
        static Result Ok() { return Result(0); }
        static Result Err(int code, const char *msg) {
            Result r(code);
            r.error_.msg = msg;
            return r;
        }

        bool ok() const { return error_.code == 0; }
        int code() const { return error_.code; }
        const char *msg() const { return error_.msg; }

    private:
        explicit Result(int code) : error_{code, nullptr} {}
        Error error_;
    };

    /// Result<T>：带返回值
    template <typename T>
    class Result {
    public:
        static Result Ok(T val) {
            Result r(0);
            r.val_ = std::move(val);
            return r;
        }
        static Result Err(int code, const char *msg) {
            Result r(code);
            r.error_.msg = msg;
            return r;
        }

        bool ok() const { return error_.code == 0; }
        int code() const { return error_.code; }
        const char *msg() const { return error_.msg; }

        T &value() { return val_; }
        const T &value() const { return val_; }
        T &&move_value() { return std::move(val_); }

    private:
        explicit Result(int code) : error_{code, nullptr} {}
        Error error_;
        T val_{};
    };

} // namespace remote_stream
