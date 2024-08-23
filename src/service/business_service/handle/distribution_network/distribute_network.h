#pragma once
#include "ld_ctrl_cmd_define.h"

class DistributeNet
{
public:
    DistributeNet();
    ~DistributeNet(){}

    void OnInit();

    int exec_handle(LDCtrlCmd::DistributionNet& data);
};
