#include "service_handle.h"
#include "aws_protocol.h"
#include "task_execute.h"
#include "service_manager.h"
#include "service_protocol.h"

namespace Aws{

namespace Iot{

namespace AwsHandle{

int volume_set_handle(void* obj, const std::string& msg)
{
    try
    {
        nlohmann::json root_json = msg;
        AwsProtocol::VolumeSet volume_set = root_json;
        volume_set.volume = volume_set.volume / 100.0;

        auto service_mng_ptr = static_cast<Aws::Iot::TaskExecute*>(obj)->GetServiceManagerPtr();
        
        ServiceProtocol::VolumeConfig volume_set_msg;
        volume_set_msg.volume = volume_set.volume;
        return service_mng_ptr->exec_service(volume_set_msg);
    }
    catch(...)
    {
        return -1;
    }
    
    return 0;
}

int voice_set_handle(void* obj, const std::string& msg)
{
    return 0;
}

}
}
}