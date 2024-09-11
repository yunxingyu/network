#pragma once

#include "ld_ctrl_cmd_define.h"
#include <atomic>
#include <thread>
#include <mutex>

class MapHandle
{
public:
    MapHandle();
    ~MapHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::MappingCtrl& data);

    int exec_handle(LDCtrlCmd::AreaSetCtrl data);

    int exec_handle(LDCtrlCmd::DeleteMap data);

    void StartUploadMappingPathThread();

    void StopUploadMappingPathThread();

    void SendMappingPathClosed(uint8_t data);

private:
    int StartMapping(LDCtrlCmd::MappingCtrl& data);  // 开始地图

    int StopMapping(LDCtrlCmd::MappingCtrl& data);  // 停止地图

    int SwitchMapping(LDCtrlCmd::MappingCtrl& data); // 切换地图

    int GetAllPath(LDCtrlCmd::MappingCtrl& data); // 获取所有路径

    void UploadMappingPath(); // 上传地图路径

    void PackBlePath(MowPath& buff, uint32_t start_pos);
private:
    std::atomic<bool> stop_thread    {true};
    std::atomic<bool> is_thread_finish {true};
    std::atomic<bool> is_upload_all_path {false};
    std::mutex map_mutex_;
};