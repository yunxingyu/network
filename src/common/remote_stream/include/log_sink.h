/**
 * @file log_sink.h
 * @brief 日志下沉接口（依赖反转）。
 *        rs_core 定义此接口；宿主侧提供实现（LdLogSink / SpdlogSink / StdioSink）。
 *        rs_core 内部不再直接 include ld_log.h，统一通过 RS_LOG_* 宏转发。
 *        本头文件仅含 C++ 标准类型，不依赖任何平台 SDK 头（守红线）。
 */

#pragma once

#include <string>

namespace remote_stream {

    /// 日志级别（与 ld_log / spdlog 对齐）
    enum class LogLevel {
        DEBUG = 0,
        INFO = 1,
        WARN = 2,
        ERROR = 3,
    };

    /**
     * @brief 日志下沉接口。
     *
     * 宿主侧注入实现后，rs_core 内部通过 RS_LOGD/I/W/E 宏输出日志。
     * 默认实现：输出到 stderr（独立进程模式无需宿主注入即可用）。
     */
    class ILogSink {
    public:
        virtual ~ILogSink() = default;

        virtual void Log(LogLevel level, const char *file, int line,
                         const char *fmt, ...) = 0;
    };

    /// 默认日志下沉：输出到 stderr（独立进程模式）
    class StdioLogSink : public ILogSink {
    public:
        void Log(LogLevel level, const char *file, int line,
                 const char *fmt, ...) override;
    };

} // namespace remote_stream
