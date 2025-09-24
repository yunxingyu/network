#pragma once

#include "ld_ctrl_cmd_define.h"
#include <atomic>
#include <thread>
#include <mutex>

typedef enum {
    REMOTE_BUILD_MAP_INIT = 0,          // 初始化 app->robot
    REMOTE_BUILD_MAP_START,             // 遥控建图开始 robot->app
    REMOTE_BUILD_MAP_PROCESS,           // 遥控建图过程中 app->robot
    REMOTE_BUILD_MAP_SUBGRAPH_COMPLETE, // 遥控建图子图完成 robot->app
    REMOTE_BUILD_MAP_CONTINUE,          // 遥控建图继续 app->robot
    REMOTE_BUILD_MAP_CONTINUE_ACC,      // acc建图继续 app->robot
    REMOTE_BUILD_MAP_PAUSE,             // 遥控建图暂停 app->robot
    REMOTE_BUILD_MAP_STOP,              // 遥控建图结束 app->robot
    REMOTE_BUILD_MAP_DONE,              // 遥控建图完成 app->robot
    REMOTE_BUILD_MAP_ACC,               // ACC自动建图 app->robot
    REMOTE_BUILD_MAP_REMOTE_TO_ACC,     // 遥控建图切acc app->robot
    REMOTE_BUILD_MAP_ACC_TO_REMOTE,     // acc切遥控建图 app->robot
    REMOTE_BUILD_MAP_REQ_CLOSE_STATUS,  // 请求设备是否在闭合状态  app -> robot
    REMOTE_BUILD_MAP_CNT
} ControlMapStatus;

const std::string MappingStr[ControlMapStatus::REMOTE_BUILD_MAP_CNT] = {
    "build_map_init", 
    "build_map_start", 
    "build_map_process", 
    "build_map_sub_complete", 
    "build_map_continue", 
    "build_map_continue_acc", 
    "build_map_pause", 
    "build_map_stop", 
    "build_map_done", 
    "build_map_acc", 
    "build_map_remote_to_acc", 
    "build_map_acc_to_remote",
    "build_map_req_close_status"
};

typedef enum {
    REMOTE_BUILD_FORBID_INIT = 0,          // 初始化 app->robot
    REMOTE_BUILD_FORBID_PROCESS,           // 遥控建图过程中 app->robot
    REMOTE_BUILD_FORBID_SUBGRAPH_COMPLETE, // 遥控建图子图完成 robot->app
    REMOTE_BUILD_FORBID_CONTINUE,          // 遥控建图继续 app->robot
    REMOTE_BUILD_FORBID_STOP,              // 遥控建图结束 app->robot
    REMOTE_BUILD_FORBID_DONE,              // 遥控建图完成 app->robot
    REMOTE_BUILD_FORBID_FAIL,              // 遥控建图完成 robot->app
    REMOTE_BUILD_FORBID_PREPROCESS,        // 遥控建图预处理 app->robot
    REMOTE_BUILD_FORBID_RESTART,           // 遥控建图重新开始 app->robot

    REMOTE_BUILD_FORBID_CNT
} ControlForbidStatus;

const std::string BuildMappingStr[ControlForbidStatus::REMOTE_BUILD_FORBID_CNT] = {
    "build_remote_forbid_init", 
    "build_remote_forbid_process", 
    "build_remote_forbid_complete", 
    "build_remote_forbid_continue", 
    "build_remote_forbid_stop", 
    "build_remote_forbid_done", 
    "build_remote_forbid_fail", 
    "build_remote_forbid_preprocess", 
    "build_remote_forbid_restart"
};

typedef enum {
    REMOTE_BUILD_DUMP_INIT = 0,             // 创建倒草区域初始化 app->robot
    REMOTE_BUILD_DUMP_PROCESS,              // 创建倒草区域过程中 app->robot
    REMOTE_BUILD_DUMP_SET,                  // 设置倒草区域点 app->rebot
    REMOTE_BUILD_DUMP_FAIL,                 // 创建倒草区域失败 robot->app
    REMOTE_BUILD_DUMP_CONTINUE,             // 创建倒草区域继续 app->robot
    REMOTE_BUILD_DUMP_FINSH,                // 创建倒草区域结束 app->robot
    REMOTE_BUILD_DUMP_CNT
} ControlDumpStatus;

const std::string BuildDumpStr[ControlDumpStatus::REMOTE_BUILD_DUMP_CNT] = {
    "build_dump_init", 
    "build_dump_process", 
    "build_dump_set", 
    "build_dump_fail", 
    "build_dump_continue", 
    "build_dump_finish"
};

class MapHandle
{
public:
    MapHandle();
    ~MapHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::MappingCtrl& data);

    int exec_handle(LDCtrlCmd::ForbidMappingCtrl& data);

    int exec_handle(LDCtrlCmd::AreaSetCtrl data);

    int exec_handle(LDCtrlCmd::RidableAreaSetCtrl data);

    int exec_handle(LDCtrlCmd::DeleteMap data);

    int exec_handle(LDCtrlCmd::DumpMappingCtrl data);

    void StartUploadMappingPathThread();

    void StopUploadMappingPathThread();

    void SendMappingPathClosed(uint8_t data);

    void SendMapSubComplete(); // 发送 build_map_sub_complete

    void SendRemoteForbidComplete(); // 发送 build_remote_forbid_complete

    void SetMappingCloseStatus(bool status);

    int exec_handle(LDCtrlCmd::ReqAllMappingPath& data);

    int exec_handle(LDCtrlCmd::CleanMode& data);

private:

    int GetAllPath(LDCtrlCmd::MappingCtrl& data); // 获取所有路径

    void UploadMappingPath(); // 上传地图路径

    void PackBlePath(MowPath& mow_path, uint32_t cur_start_pos, uint32_t cur_send_pos);

    void ReplyBuildMapCmd(const std::string &cmd, const std::string &mapping_cmd);

    /**
     * @brief 检查倒草区域是否有效
     * 
     * @param data 
     */
    void CheckDumpArea(const LDCtrlCmd::DumpMappingCtrl& data);

private:
    std::atomic<bool> send_path_thread_status_  {false};
    std::atomic<bool> is_upload_all_path {false};
    std::atomic<bool> mapping_is_close_ {false};
    std::mutex map_mutex_;

    uint32_t last_start_pos_        {0};        // 前一次发送的路径起始点位
    uint32_t last_send_pos_         {0};        // 前一次发送的路径点数
};