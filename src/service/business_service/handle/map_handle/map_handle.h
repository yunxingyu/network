#pragma once

#include "ld_ctrl_cmd_define.h"

class MapHandle
{
public:
    MapHandle();
    ~MapHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::MappingCtrl& data);

private:

};