#include "platform_param.h"
#include "dev_param_info.h"
#include "machine_info.h"

namespace Aws {

namespace Iot {

PlatFormParam::PlatFormParam()
{
}

void PlatFormParam::OnInit()
{
    std::string sn = MachineInfo::dev_sn;

    // 订阅话题
    will_topic_ =       "$aws/things/"+sn+"/shadow/name/property/update"; 
    service_topic_ =    "$aws/things/"+sn+"/shadow/name/service/update";
    documents_topic_ =  "$aws/things/" + sn + "/shadow/name/service/update/documents";

    reply_topic_ =      "$aws/things/"+sn+"/shadow/name/reply/update";
    property_topic_ =   "$aws/things/"+sn+"/shadow/name/property/update";

    reply_topic_ =      "$aws/things/"+sn+"/shadow/name/property/update";  // xcy add. 
}

}
}