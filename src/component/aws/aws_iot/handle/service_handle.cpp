#include "service_handle.h"
#include "service_protocol.h"

namespace Aws{

namespace Iot{

int ServiceHandle::volume_set_handle(void* obj, const std::string& msg)
{
    try
    {
        nlohmann::json root_json = msg;
        VolumeSet volume_set = root_json;

        volume_set.volume = volume_set.volume / 100.0;
    }
    catch(...)
    {
        return -1;
    }
    
    return 0;
}

int ServiceHandle::voice_set_handle(void* obj, const std::string& msg)
{
    return 0;
}

}
}