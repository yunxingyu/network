/**
 * @file ld_log_sink.cpp
 * @brief LdLogSink 实现：转发到 ld_log 宏。
 */

#include "ld_log_sink.h"

#include <cstdarg>
#include <cstdio>

#include "ld_log.h"

namespace remote_stream {

    void LdLogSink::Log(LogLevel level, const char *file, int line,
                        const char *fmt, ...) {
        char buf[512];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);

        switch (level) {
        case LogLevel::DEBUG: LOGD("%s", buf); break;
        case LogLevel::INFO: LOGI("%s", buf); break;
        case LogLevel::WARN: LOGW("%s", buf); break;
        case LogLevel::ERROR: LOGE("%s", buf); break;
        }
        (void)file;
        (void)line;
    }

} // namespace remote_stream
