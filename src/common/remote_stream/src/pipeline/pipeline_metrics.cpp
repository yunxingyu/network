/**
 * @file pipeline_metrics.cpp
 * @brief PipelineMetrics::DumpLog 实现。
 */

#include "pipeline_metrics.h"

#include <cstdio>
#include <string>

namespace remote_stream {

    void PipelineMetrics::DumpLog() const {
        char ts[32];
        time_t now = time(nullptr);
        struct tm tm_buf;
        localtime_r(&now, &tm_buf);
        strftime(ts, sizeof(ts), "%H:%M:%S", &tm_buf);

        printf("[%s] PipelineMetrics: "
               "encoded=%lld dropped=%lld avg_us=%.0f sent=%lld skipped=%lld "
               "bitrate=%d remb_limited=%d reconnect=%d "
               "idr=%d token_refresh=%d token_expire=%d connected_sec=%d\n",
               ts,
               (long long)frames_encoded, (long long)frames_dropped, avg_encode_us,
               (long long)frames_sent, (long long)frames_skipped,
               current_bitrate_bps, remb_limited_count, reconnect_count,
               request_idr_count, token_refresh_count, token_expire_count,
               total_connected_sec);
    }

} // namespace remote_stream
