#include "platform_param.h"

namespace Aws {

namespace Iot {

PlatFormParam::PlatFormParam()
{
}

void PlatFormParam::OnInit()
{
    //初始化参数
    will_topic_ =       "$aws/things/"+sn_+"/shadow/name/property/update";
    service_topic_ =    "$aws/things/"+sn_+"/shadow/name/service/update";
    reply_topic_ =      "$aws/things/"+sn_+"/shadow/name/reply/update";
    property_topic_ =   "$aws/things/"+sn_+"/shadow/name/property/update";
}

void PlatFormParam::RequestAwsHost(std::string& user_id)
{
    //请求AWS主机
    user_id_ = user_id;
}

}
}