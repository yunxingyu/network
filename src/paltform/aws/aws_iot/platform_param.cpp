#include "platform_param.h"
#include "dev_param_info.h"
#include "machine_info.h"

namespace Aws {

namespace Iot {

PlatFormParam::PlatFormParam()
{
}


/**
 * @brief service_topic_:app下发的指令及设备回复指令的topic
 *        property_topic_:设备更新影子属性的topic
 *        documents_topic_:设备回复完成后影子属性返回的当前影子文档
 *        will_topic_:设备遗嘱消息主题，这里只做mqtt连接断开时的遗嘱消息
 */
void PlatFormParam::OnInit()
{
    std::string sn = MachineInfo::dev_sn;

    // 订阅话题
    service_topic_ =    "$aws/things/"+sn+"/shadow/name/service/update";
    documents_topic_ =  "$aws/things/" + sn + "/shadow/name/service/update/documents";

    property_topic_ =   "$aws/things/"+sn+"/shadow/name/property/update";

    // 目前MGS机器设置这个后无法连接iot，报错：Remote endpoint rejected the CONNECT attempt by returning an unsuccessful CONNACK
    // will_topic_ = "/lwt/things/" + sn + "/shadow/name/property/update";

    will_topic_ = reply_topic_ = property_topic_;

    will_topic_ = "$aws/things/"+sn+"/shadow/property/update";
}

}
}