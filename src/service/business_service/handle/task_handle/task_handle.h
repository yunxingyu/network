#pragma once

#include "ld_ctrl_cmd_define.h"
#include "cloud_upload_inf.h"

class TaskHandle
{
public:
    TaskHandle();
    ~TaskHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::MowTaskCtrl& data);
    int exec_handle(LDCtrlCmd::ReqAllPath& data);
    int exec_handle(LDCtrlCmd::StopAllTasks& data);

private:
    int StartCharge();

    int StopCharge();

    int StartMowTask();

    int StartMowAreaTask(std::string& data);

    int StopAreaMowTask();

    int StopMowTask();

    int PauseMowTask();

    int StartNavTask(LDCtrlCmd::MowPoint& data);

    int StartRegionMowTask(std::string& data);

    int StopRegionMowTask();

    int StartMowRidTask();

    int SendMowRegular(std::string& data);

    int StartDumpGrassTask();
    
    int StopDumpGrassTask();

    void ReqAllPath(); // 请求所有路径

    int DeleteSubMap(LDCtrlCmd::DeleteSubMap& data);

    int UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len);

    int UploadDataToCloud(const std::string& upload_param,const std::string& file_path);
    
private:
    bool stop_thread_   {false};
    bool is_path_upload_thread_finish {true};

    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
};