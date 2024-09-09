#pragma once

#include "ld_ctrl_cmd_define.h"
#include <mutex>

class CtrlHandle
{
public:
    CtrlHandle();
    ~CtrlHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::OtaStart& data);

    int exec_handle(LDCtrlCmd::PinInput& data);

    int exec_handle(LDCtrlCmd::PinCodeReset& data);

    int exec_handle(LDCtrlCmd::LocalTime& data);

    int exec_handle(LDCtrlCmd::FactoryReset& data);

    int exec_handle(LDCtrlCmd::FindDev& data);

    int exec_handle(LDCtrlCmd::RemoteControl& data);

    void factory_reset();
private:
    int aws_s3_download_ota(LDCtrlCmd::OtaStart& data); // 下载固件

    void ota_download_progress(int progress);

private:
    std::mutex ota_mutex_;
};
