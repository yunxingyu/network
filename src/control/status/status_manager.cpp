#include "status_manager.h"
#include "iot_control_manager.h"
#include "iot_interface.h"

StatusManager::StatusManager(IotControlManager* iot_control_manager_ptr) : iot_control_mng_ptr_(iot_control_manager_ptr)
{

}

void StatusManager::OnInit()
{
    std::thread(&StatusManager::ListenStatusThread, this).detach();
}

void StatusManager::ListenStatusThread()
{
    while (true)
    {
        auto iot_client = iot_control_mng_ptr_->GetIotClientPtr();
        if(iot_client){
            iot_client->PubDevData(PubDevDataType::DEV_STATUS, "");
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        // TODO: listen status
    }
}