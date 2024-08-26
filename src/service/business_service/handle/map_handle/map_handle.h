#pragma once

#include "ld_ctrl_cmd_define.h"

class MapHandle
{
public:
    MapHandle();
    ~MapHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::MappingCtrl& data);

    int exec_handle(LDCtrlCmd::AreaSetCtrl data);

    int exec_handle(LDCtrlCmd::DeleteMap data);

    void delete_map_info();
    
private:
    int StartMapping(LDCtrlCmd::MappingCtrl& data);  // 开始地图

    int StopMapping(LDCtrlCmd::MappingCtrl& data);  // 停止地图

    int SwitchMapping(LDCtrlCmd::MappingCtrl& data); // 切换地图
};