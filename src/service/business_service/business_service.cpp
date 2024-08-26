#include "business_service.h"

BusinessService::BusinessService()
{
    distribute_net_ptr_ = std::make_shared<DistributeNet>();
    ctrl_handle_ptr_ = std::make_shared<CtrlHandle>();
    param_handle_ptr_ = std::make_shared<ParamHandle>();
    map_handle_ptr_ = std::make_shared<MapHandle>();
    task_handle_ptr_ = std::make_shared<TaskHandle>();
}

void BusinessService::OnInit()
{
    distribute_net_ptr_->OnInit();
    ctrl_handle_ptr_->OnInit();
    param_handle_ptr_->OnInit();
}

int BusinessService::exec_handle(LDCtrlCmd::DistributionNet data)
{
    if(distribute_net_ptr_){
        return distribute_net_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ParamSet data)
{
    if(param_handle_ptr_){
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::VoiceSet data)
{
    if(param_handle_ptr_){
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::MowTaskCtrl data)
{
    if(task_handle_ptr_){
        return task_handle_ptr_->exec_handle(data);
    }
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::MappingCtrl data)
{
    return 0;   
}

int BusinessService::exec_handle(LDCtrlCmd::AreaSetCtrl data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::DeleteMap data)
{
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::OtaStart data)
{
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::PinInput data)
{    
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::PinCodeReset data)
{
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::LocalTime data)
{
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::FactoryReset data)
{
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::FindDev data)
{
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::RemoteControl data)
{
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}