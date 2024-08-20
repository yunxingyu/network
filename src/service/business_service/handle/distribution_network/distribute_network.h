#pragma once
#include "ld_ctrl_cmd_define.h"

class DistributeNet
{
public:
    DistributeNet();
    ~DistributeNet(){}

    void OnInit();

    int exec_handle(LDCtrlCmd::DistributionNet& data);
private:
    int UserAuthentication(int user_id); //用户认证
};
