#pragma once

// 文本日志
#define DEVICE_TEXT_LOG_FILE_PATH   "/mnt/UDISK/mp_data/logs"
// 数据闭环图像日志
#define CLOSED_LOOP_FILE_DIR        "/mnt/UDISK/mp_data/closed_loops"
// drc日志
#define DRC_FILE_DIR                "/mnt/UDISK/mp_data/unsensitive_drcs"
// rtk原始数据日志
#define DEVICE_RTK_LOG_FILE_DIR     "/mnt/UDISK/mp_data/rtks"
// 崩溃日志
#define CORE_DUMP_FILE_DIR          "/mnt/UDISK/mp_data/coredump"
// 系统崩溃日志（pstore：真实崩溃转储 + ramoops 内核 console 快照）
#define SYSTEM_CORE_DUMP_FILE_DIR   "/sys/fs/pstore"

#define TXT_LOG_TYPE            0
#define IMAGE_LOG_TYPE          1
#define DRC_LOG_TYPE            2
#define RTK_LOG_TYPE            3
#define CORE_DUMP_TYPE          4
#define SYSTEM_CORE_DUMP_TYPE   5
