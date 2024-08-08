#include "service_protocol_handle.h"

namespace ServiceProtocol
{

int ParseHandle::volume_set_handle(IotProtocolType protocol_type, const char* data, int len)
{
    auto[ret, stru_data] = CreateParse(protocol_type).parse_to_volume_config(data, len);
    if(!ret){
        return -1;
    }

    return -1;
}

int ParseHandle::distribute_net_handle(IotProtocolType protocol_type, const char* data, int len)
{

    auto[ret, stru_data] = CreateParse(protocol_type).parse_to_distribute_net(data, len);
    if(!ret){
        return -1;
    }

    return -1;
}

}