#pragma once

#include "protocol_define.h"

namespace Protocol{

class ProtocolCovertBase
{
public:
    virtual ~ProtocolCovertBase() {}

    virtual bool covert_to_protocol(const char* data, int len, VolumeConfig& protocol_data) = 0;

    virtual bool covert_to_protocol(const char* data, int len, DistributionNet& protocol_data) = 0;
};

}
