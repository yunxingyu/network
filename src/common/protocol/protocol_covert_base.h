#pragma once

#include "service_protocol.h"
#include <utility>

namespace Protocol{

class ProtocolCovertBase
{
public:
    virtual ~ProtocolCovertBase() {}

    virtual bool covert_to_protocol(const char* data, int len, VolumeConfig& protocol_data)
    {
        return false;
    }

    virtual bool covert_to_protocol(const char* data, int len, DistributionNet& protocol_data)
    {
        return false;
    }

};

}
