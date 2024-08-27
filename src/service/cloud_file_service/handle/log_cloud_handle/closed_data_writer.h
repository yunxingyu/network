#pragma once

#include <string>
#include <memory>
#include "shared_memory.h"

class ClosedDataWriter
{
public:
    ClosedDataWriter();
    ~ClosedDataWriter();

    void OnInit(); // 初始化

    void WriteClosedData(); // 写入日志

private:
    std::string cl_drc_name_;
    std::string cl_drc_path_;
    std::shared_ptr<SharedMemory> shm_closed_loop_ptr_  {nullptr}; // 数据闭环
    int32_t cl_cur_size = 0;
};