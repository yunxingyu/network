#include "business_service.h"

BusinessService::BusinessService() : distribute_net_ptr_(std::make_shared<DistributeNet>()  ), 
                                     ctrl_handle_ptr_(std::make_shared<CtrlHandle>()), 
                                     param_handle_ptr_(std::make_shared<ParamHandle>()), 
                                     map_handle_ptr_(std::make_shared<MapHandle>()), 
                                     task_handle_ptr_(std::make_shared<TaskHandle>()) {}

void BusinessService::OnInit()
{
    distribute_net_ptr_->OnInit();
    ctrl_handle_ptr_->OnInit();
    param_handle_ptr_->OnInit();
    task_handle_ptr_->OnInit();
}

int BusinessService::exec_handle(LDCtrlCmd::DistributionNet data)
{
#ifdef TEST
    return -1;
#endif
    if(distribute_net_ptr_){
        return distribute_net_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ParamSet data)
{
#ifdef TEST
    return -1;
#endif
    if(param_handle_ptr_){
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::NestParamSet data)
{
#ifdef TEST
    return -1;
#endif
    if(param_handle_ptr_){
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::VoiceSet data)
{
#ifdef TEST
    return -1;
#endif
    if(param_handle_ptr_){
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::GetAllProperty data)
{
    if(param_handle_ptr_){
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::MowTaskCtrl data)
{
#ifdef TEST
    return -1;
#endif
    if(task_handle_ptr_){
        return task_handle_ptr_->exec_handle(data);
    }
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::StopAllTasks data)
{
 if(task_handle_ptr_){
        return task_handle_ptr_->exec_handle(data);
    }
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::MappingCtrl data)
{
#ifdef TEST
    return -1;
#endif
    if(map_handle_ptr_){
        return map_handle_ptr_->exec_handle(data);
    }
    return 0;   
}

int BusinessService::exec_handle(LDCtrlCmd::DumpMappingCtrl data)
{
    if(map_handle_ptr_){
        return map_handle_ptr_->exec_handle(data);
    }
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::BridgeMappingCtrl data) {
    if (map_handle_ptr_) {
        return map_handle_ptr_->exec_handle(data);
    }
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::BorderMappingCtrl data) {
    if (map_handle_ptr_) {
        return map_handle_ptr_->exec_handle(data);
    }
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::ReqAllPath data)
 {
#ifdef TEST
    return -1;
#endif
   if(task_handle_ptr_){
        return task_handle_ptr_->exec_handle(data);
    }
    return 0;  
 }

int BusinessService::exec_handle(LDCtrlCmd::ForbidMappingCtrl data)
{
    if(map_handle_ptr_){
        return map_handle_ptr_->exec_handle(data);
    }
    return 0;   
}

int BusinessService::exec_handle(LDCtrlCmd::AreaSetCtrl data)
{
#ifdef TEST
    return -1;
#endif
    if(map_handle_ptr_){
        return map_handle_ptr_->exec_handle(data);
    }
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::DeleteMap data)
{
#ifdef TEST
    return -1;
#endif
    if(map_handle_ptr_){
        return map_handle_ptr_->exec_handle(data);
    }
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::OtaStart data)
{
#ifdef TEST
    return -1;
#endif
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::PinInput data)
{  
#ifdef TEST
    return -1;
#endif  
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::PinCodeReset data)
{
#ifdef TEST
    return -1;
#endif
    if(ctrl_handle_ptr_){
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::LocalTime data)
{
#ifdef TEST
    return -1;
#endif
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


int BusinessService::exec_handle(LDCtrlCmd::UserUnbind data) {
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ClearRTKMove data) {
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ClearErrCode data) {
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ClearEveCode data) {
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::AlgorithmFactoryTest data) {
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::AntiLossRadius data) {
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ExitRemote data){
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::NestMowStart data){
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::NestMowStop data){
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::MaintenanceSwitchData data){
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::MaintenanceCheckData data){
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::MaintenanceCtrlData data){
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::MowRemote data)
{
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ReqAllMappingPath data) {
    if (map_handle_ptr_) {
        return map_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::CleanMode data) {
    if (map_handle_ptr_) {
        return map_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::DeviceConfig data) {
    if (param_handle_ptr_) {
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::NetConfig data) {
    if (param_handle_ptr_) {
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::MowRegularCtrl data) {
    if (map_handle_ptr_) {
        return map_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::MultiMapCtl data) {
    if(map_handle_ptr_){
        return map_handle_ptr_->exec_handle(data);
    }
    return 0;
}

int BusinessService::exec_handle(LDCtrlCmd::CtlRtkBaseSet data) {
    if (param_handle_ptr_) {
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::SyncPosition data) {
    if (param_handle_ptr_) {
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ReqRtkBaseInfo data) {
    if (param_handle_ptr_) {
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::SetOpenLightInfo data) {
    if (param_handle_ptr_) {
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::RemoteStream data) {
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::ReqMpDataList data) {
    if (param_handle_ptr_) {
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::EdgeCutCtrl data) {
    if (ctrl_handle_ptr_) {
        return ctrl_handle_ptr_->exec_handle(data);
    }
    return -1;
}

int BusinessService::exec_handle(LDCtrlCmd::UploadMpDataFile data) {
    if (param_handle_ptr_) {
        return param_handle_ptr_->exec_handle(data);
    }
    return -1;
}
