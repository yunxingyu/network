#include "platform_param.h"
#include "dev_param_info.h"

namespace Aws {

namespace Iot {

PlatFormParam::PlatFormParam()
{
}

void PlatFormParam::OnInit()
{
    std::string sn = DevParamInfo::dev_sn;
    //初始化参数
    will_topic_ =       "$aws/things/"+sn+"/shadow/name/property/update";
    service_topic_ =    "$aws/things/"+sn+"/shadow/name/service/update";
    reply_topic_ =      "$aws/things/"+sn+"/shadow/name/reply/update";
    property_topic_ =   "$aws/things/"+sn+"/shadow/name/property/update";
}

}
}