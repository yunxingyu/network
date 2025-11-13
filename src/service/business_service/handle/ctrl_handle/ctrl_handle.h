#pragma once

#include "ld_ctrl_cmd_define.h"
#include <mutex>

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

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

    int exec_handle(LDCtrlCmd::UserUnbind data);

    int exec_handle(LDCtrlCmd::ClearRTKMove data);

    int exec_handle(LDCtrlCmd::ClearErrCode data);
    int exec_handle(LDCtrlCmd::ClearEveCode data);
    
    int exec_handle(LDCtrlCmd::AlgorithmFactoryTest data);

    int exec_handle(LDCtrlCmd::AntiLossRadius data);
    int exec_handle(LDCtrlCmd::MowRemote data);
    
    void factory_reset();

    bool Get_factory_test_flag() { return factory_test_flag_; }
    void Set_factory_test_flag(bool data) { factory_test_flag_ = data; }

    int exec_handle(LDCtrlCmd::ExitRemote data);

    int exec_handle(LDCtrlCmd::NestMowStart data);
    int exec_handle(LDCtrlCmd::NestMowStop data);

private:
    int aws_s3_download_ota(LDCtrlCmd::OtaStart& data); // 下载固件

    void ota_download_progress(int progress);

private:
    std::mutex ota_mutex_;
    int ota_upgrade_type_;  // 1-是静默升级  0是普通下载
    bool factory_test_flag_;
};
