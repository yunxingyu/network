#pragma once

// 日志文件路径
#define DEVICE_TEXT_LOG_FILE_PATH   "/mnt/UDISK/mp_data/logs"
#define MAX_TXT_LOG_SIZE        (4 * 1024 * 1024)        // 文本日志大小
#define MAX_TXT_LOG_NUM         100                       // 文本日志数量

#define CLOSED_LOOP_FILE_DIR    "/mnt/UDISK/mp_data/closed_loops"
#define CLOSED_LOOP_FILE_SIZE   (4 * 1024 * 1024)
#define CLOSED_LOOP_FILE_NUM    50

#define DRC_FILE_DIR "/mnt/UDISK/mp_data/drcs"

#define TXT_LOG_TYPE            0
#define IMAGE_LOG_TYPE          1
#define DRC_LOG_TYPE            2