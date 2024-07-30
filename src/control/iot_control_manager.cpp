#include "iot_control_manager.h"
#include "iot_env.h"

IotControlManager::IotControlManager(IotEnv* env) : env_ptr(env) {
    zmq_client_ptr_ = std::make_shared<ZmqClient>(this);
    status_mng_ptr_ = std::make_shared<StatusManager>(this);
}

void IotControlManager::OnInit() {
    zmq_client_ptr_->OnInit();
    status_mng_ptr_->OnInit();
}

std::shared_ptr<IotInterface> IotControlManager::GetIotClientPtr()
{
    if(env_ptr){
        return env_ptr->GetIotClientPtr();
    }
    return nullptr;
}

void IotControlManager::process_cmd(VolumeCtrlData data)
{
    VolumeCtrl volume;
    volume.ExecCtrl(data);
}