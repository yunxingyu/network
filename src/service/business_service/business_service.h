#pragma once

#include <string>
#include "distribute_network.h"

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

    void OnInit();

    int exec_handle(LDCtrlCmd::DistributionNet data);

    int exec_handle(LDCtrlCmd::ParamSet data);

    int exec_handle(LDCtrlCmd::VoiceSet data);

    int exec_handle(LDCtrlCmd::MowTaskCtrl data);

    int exec_handle(LDCtrlCmd::MappingCtrl data);

    int exec_handle(LDCtrlCmd::AreaSet data);

    int exec_handle(LDCtrlCmd::DeleteMap data);

    int exec_handle(LDCtrlCmd::OtaStart data);

    int exec_handle(LDCtrlCmd::PinInput data);

    int exec_handle(LDCtrlCmd::PinCodeReset data);

    int exec_handle(LDCtrlCmd::LocalTime data);

    int exec_handle(LDCtrlCmd::FactoryReset data);

    int exec_handle(LDCtrlCmd::FindDev data);

    int exec_handle(LDCtrlCmd::RemoteControl data);

private:
    std::shared_ptr<DistributeNet> distribute_net_ptr_  {nullptr};
};