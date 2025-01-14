#pragma once
#include "ld_ctrl_cmd_define.h"
#include <thread>

class DistributeNet
{
public:
    DistributeNet();
    ~DistributeNet(){}

    void OnInit();

    int exec_handle(LDCtrlCmd::DistributionNet& data);

private:
    void StartDistributeNet();
    void StopDistributeNet();
    void DistributeNetThread();
    void ReplyResult(uint8_t result);

private:
    std::thread distribution_thread_;
    bool distribution_thread_status_   {false};
    std::string ssid = "";
    std::string pwd = "";
};
