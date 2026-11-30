#pragma once

#include <string>
#include "distribute_network.h"
#include "ctrl_handle.h"
#include "param_handle.h"
#include "task_handle.h"
#include "map_handle.h"

class BusinessService
{
private:
    BusinessService();
public:
    ~BusinessService(){}

    static BusinessService* Instance()
    {
        static BusinessService instance;
        return &instance;
    }

    std::shared_ptr<MapHandle> GetMapHandle()
    {
        return map_handle_ptr_;
    }

    std::shared_ptr<CtrlHandle> GetCtrlHandle()
    {
        return ctrl_handle_ptr_;
    }

    void OnInit();

    int exec_handle(LDCtrlCmd::DistributionNet data);

    int exec_handle(LDCtrlCmd::ParamSet data);

    int exec_handle(LDCtrlCmd::NestParamSet data);

    int exec_handle(LDCtrlCmd::VoiceSet data);

    int exec_handle(LDCtrlCmd::GetAllProperty data);

    int exec_handle(LDCtrlCmd::MowTaskCtrl data);

    int exec_handle(LDCtrlCmd::MappingCtrl data);

    int exec_handle(LDCtrlCmd::DumpMappingCtrl data);

    int exec_handle(LDCtrlCmd::BridgeMappingCtrl data);

    int exec_handle(LDCtrlCmd::BorderMappingCtrl data);

    int exec_handle(LDCtrlCmd::ReqAllPath data);

    int exec_handle(LDCtrlCmd::ForbidMappingCtrl data);

    int exec_handle(LDCtrlCmd::AreaSetCtrl data);

    int exec_handle(LDCtrlCmd::DeleteMap data);

    int exec_handle(LDCtrlCmd::OtaStart data);

    int exec_handle(LDCtrlCmd::PinInput data);

    int exec_handle(LDCtrlCmd::PinCodeReset data);

    int exec_handle(LDCtrlCmd::LocalTime data);

    int exec_handle(LDCtrlCmd::FactoryReset data);

    int exec_handle(LDCtrlCmd::FindDev data);

    int exec_handle(LDCtrlCmd::RemoteControl data);

    int exec_handle(LDCtrlCmd::StopAllTasks data);

    int exec_handle(LDCtrlCmd::UserUnbind data);

    int exec_handle(LDCtrlCmd::ClearRTKMove data);

    int exec_handle(LDCtrlCmd::ClearErrCode data);
    int exec_handle(LDCtrlCmd::ClearEveCode data);
    
    int exec_handle(LDCtrlCmd::AlgorithmFactoryTest data);

    int exec_handle(LDCtrlCmd::AntiLossRadius data); 
    int exec_handle(LDCtrlCmd::ExitRemote data);

    int exec_handle(LDCtrlCmd::ReqAllMappingPath data);

    int exec_handle(LDCtrlCmd::CleanMode data);

    int exec_handle(LDCtrlCmd::MowRemote data);
    
    int exec_handle(LDCtrlCmd::DeviceConfig data);

    int exec_handle(LDCtrlCmd::NetConfig data);

    int exec_handle(LDCtrlCmd::NestMowStart data);

    int exec_handle(LDCtrlCmd::NestMowStop data);
    int exec_handle(LDCtrlCmd::MowRegularCtrl data);

    int exec_handle(LDCtrlCmd::MultiMapCtl data);

    int exec_handle(LDCtrlCmd::CtlRtkBaseSet data);
    int exec_handle(LDCtrlCmd::ReqRtkBaseInfo data);
    int exec_handle(LDCtrlCmd::SyncPosition data);
    int exec_handle(LDCtrlCmd::SetOpenLightInfo data);

    int exec_handle(LDCtrlCmd::RemoteStream data);
    int exec_handle(LDCtrlCmd::EdgeCutCtrl data);

    int exec_handle(LDCtrlCmd::MaintenanceSwitchData data);
    int exec_handle(LDCtrlCmd::MaintenanceCheckData data);
    int exec_handle(LDCtrlCmd::MaintenanceCtrlData data);
    int exec_handle(LDCtrlCmd::ReqMpDataList data);
    int exec_handle(LDCtrlCmd::UploadMpDataFile data);

private:
    std::shared_ptr<DistributeNet> distribute_net_ptr_  {nullptr};
    std::shared_ptr<CtrlHandle> ctrl_handle_ptr_   {nullptr};
    std::shared_ptr<ParamHandle> param_handle_ptr_     {nullptr};
    std::shared_ptr<MapHandle> map_handle_ptr_   {nullptr};
    std::shared_ptr<TaskHandle> task_handle_ptr_     {nullptr};
};