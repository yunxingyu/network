#pragma once

#include "ld_ctrl_cmd_define.h"
#include <mutex>
#include <memory>
#include <atomic>

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

class CloudDownloadInf;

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

    int32_t Get_maintenance_switch() { return maintenance_switch_; }

    int exec_handle(LDCtrlCmd::ExitRemote data);

    int exec_handle(LDCtrlCmd::NestMowStart data);
    int exec_handle(LDCtrlCmd::NestMowStop data);
    int exec_handle(LDCtrlCmd::RemoteStream data);

    int exec_handle(LDCtrlCmd::EdgeCutCtrl data);

    int exec_handle(LDCtrlCmd::MaintenanceSwitchData data);
    int exec_handle(LDCtrlCmd::MaintenanceCheckData data);
    int exec_handle(LDCtrlCmd::MaintenanceCtrlData data);

    /**
     * @brief 停止静默升级下载（当地图上传或OTA任务开始时调用）
     */
    void StopSilentOtaDownload();

    /**
     * @brief 检查是否正在下载静默升级
     * @return true 正在下载，false 未在下载
     */
    bool IsDownloadingSilentOta() const;

private:
    int aws_s3_download_ota(LDCtrlCmd::OtaStart& data); // 下载固件

    void ota_download_progress(int progress);

    /**
     * @brief 保存静默升级版本号到文件
     * @param version 版本号
     * @return true 保存成功，false 保存失败
     */
    bool SaveSilentOtaVersion(const std::string& version);

private:
    std::mutex ota_mutex_;
    int ota_upgrade_type_;  // 1-是静默升级  0是普通下载
    bool factory_test_flag_;
    std::atomic<bool> is_downloading_silent_ota_ {false};  // 是否正在下载静默升级
    std::shared_ptr<CloudDownloadInf> silent_ota_download_inf_;  // 静默升级下载对象
    std::mutex silent_ota_download_mutex_;  // 保护静默升级下载对象的互斥锁
    int32_t maintenance_switch_{0};
};
