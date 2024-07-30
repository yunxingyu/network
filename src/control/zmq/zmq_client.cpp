#include "zmq_client.h"
#include "iot_control_manager.h"

ZmqClient::ZmqClient(IotControlManager* iot_control_manager_ptr) : iot_control_mng_ptr_(iot_control_manager_ptr) {

}

void ZmqClient::OnInit()
{
    
}

void ZmqClient::RegisterCallback(int event_id, std::function<void(int, const std::string)> callback)
{

}