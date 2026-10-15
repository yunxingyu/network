/**
 * @file rs_log.h
 * @brief remote_stream 统一日志宏。经全局 ILogSink 转发，消除对 ld_log 的直接依赖。
 *        RsDaemon::Run() 初始化时注入 LdLogSink / StdioLogSink。
 */

#pragma once

#include "log_sink.h"

namespace remote_stream {

    /// 全局日志下沉（RsDaemon 初始化时设置，默认 stderr）
    ILogSink *GlobalLogSink();
    void SetGlobalLogSink(ILogSink *sink);

    /// 格式化日志并转发到全局 sink
    void Log(LogLevel level, const char *file, int line, const char *fmt, ...);

} // namespace remote_stream

// ── 日志宏（替代 ld_log 的 LOGI/LOGW/LOGE/LOGD）─────────────────────────

#define RS_LOGD(fmt, ...) remote_stream::Log(remote_stream::LogLevel::DEBUG, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
#define RS_LOGI(fmt, ...) remote_stream::Log(remote_stream::LogLevel::INFO, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
#define RS_LOGW(fmt, ...) remote_stream::Log(remote_stream::LogLevel::WARN, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
#define RS_LOGE(fmt, ...) remote_stream::Log(remote_stream::LogLevel::ERROR, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
