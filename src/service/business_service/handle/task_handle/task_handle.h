#pragma once

#include "ld_ctrl_cmd_define.h"

class TaskHandle
{
public:
    TaskHandle();
    ~TaskHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::MowTaskCtrl& data);

private:
    int StartCharge();

    int StopCharge();

    int StartMowTask();

    int StartMowAreaTask();

    int StopMowTask();

    int StartNavTask(LDCtrlCmd::MowPoint& data);

    int SendMowRegular(LDCtrlCmd::MowRegular& data);
};