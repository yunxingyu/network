#include "business_service.h"
#include "network_config.h"

BusinessService::BusinessService()
{
    distribute_net_ptr_ = std::make_shared<DistributeNet>();
}

void BusinessService::OnInit()
{
    NetworkConfig::Instance()->OnInit();
    distribute_net_ptr_->OnInit();
}

int BusinessService::exec_handle(LDCtrlCmd::DistributionNet data)
{
    if(distribute_net_ptr_){
        distribute_net_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ParamSet data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::VoiceSet data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::MowTaskCtrl data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::MappingCtrl data)
{
    return 0;   
}

int BusinessService::exec_handle(LDCtrlCmd::AreaSet data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::DeleteMap data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::OtaStart data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::PinInput data)
{    
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::PinCodeReset data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::LocalTime data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::FactoryReset data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::FindDev data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::RemoteControl data)
{
    return 0;
}