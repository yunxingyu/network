/**
 * @file log_sink.cpp
 * @brief 全局日志下沉 + StdioLogSink 实现。
 */

#include "rs_log.h"

#include <cstdarg>
#include <cstdio>
#include <ctime>

namespace remote_stream {

    // ── 全局 sink ────────────────────────────────────────────────────────────

    static ILogSink *g_log_sink = nullptr;

    ILogSink *GlobalLogSink() {
        if (!g_log_sink) {
            static StdioLogSink s_default;
            g_log_sink = &s_default;
        }
        return g_log_sink;
    }

    void SetGlobalLogSink(ILogSink *sink) {
        g_log_sink = sink;
    }

    void Log(LogLevel level, const char *file, int line, const char *fmt, ...) {
        va_list args;
        va_start(args, fmt);
        if (auto *sink = GlobalLogSink()) {
            char buf[1024];
            vsnprintf(buf, sizeof(buf), fmt, args);
            sink->Log(level, file, line, "%s", buf);
        }
        va_end(args);
    }

    // ── StdioLogSink ─────────────────────────────────────────────────────────

    void StdioLogSink::Log(LogLevel level, const char *file, int line,
                           const char *fmt, ...) {
        const char *level_str = "?";
        switch (level) {
        case LogLevel::DEBUG: level_str = "D"; break;
        case LogLevel::INFO: level_str = "I"; break;
        case LogLevel::WARN: level_str = "W"; break;
        case LogLevel::ERROR: level_str = "E"; break;
        }

        char ts[32];
        time_t now = time(nullptr);
        struct tm tm_buf;
        localtime_r(&now, &tm_buf);
        strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tm_buf);

        fprintf(stderr, "[%s] [%s] [%s:%d] ", ts, level_str, file, line);

        va_list args;
        va_start(args, fmt);
        vfprintf(stderr, fmt, args);
        va_end(args);

        fprintf(stderr, "\n");
        fflush(stderr);
    }

} // namespace remote_stream
