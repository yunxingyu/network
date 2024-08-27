#pragma once

#include <string>
#include <memory>
#include "shm_mpmc_frame.h"

class LogWriter
{
public:
    LogWriter();
    ~LogWriter();

    void OnInit(); // 初始化

    void WriteLogData(); // 写入日志
private:
    std::string log_file_name_;
    std::string log_file_path_;
    std::shared_ptr<ShmMpmcFrame> log_consumer_ptr_     {nullptr};
    int32_t txt_cur_size_ {0};
};