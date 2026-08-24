/**
 * @file ld_log_sink.h
 * @brief ILogSink 适配器：转发到 ld_log 宏（LOGI/LOGW/LOGE/LOGD）。
 *        独立进程模式使用；network 宿主有自己的一份副本。
 */

#pragma once

#include "log_sink.h"

namespace remote_stream {

    /// ld_log → ILogSink 适配器
    class LdLogSink : public ILogSink {
    public:
        void Log(LogLevel level, const char *file, int line,
                 const char *fmt, ...) override;
    };

} // namespace remote_stream
