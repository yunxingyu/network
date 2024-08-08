#include "service_manager.h"
#include "service_global_defined.h"
#include "service_josn_parse.h"
#include <memory>
#include <map>

namespace Protocol
{

class CovertProtocol
{

public:
    CovertProtocol(){
        handle_map_ = {
            {IotCmd::IOT_CMD_VOLUME_SET, std::bind(&ParseHandle::volume_set_handle, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3)},
            {IotCmd::IOT_CMD_DISTRIBUTE_NET, std::bind(&ParseHandle::distribute_net_handle, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3)}
        };
    }
    
    int send_message(IotCmd cmd, IotProtocolType protocol_type, const char* data, int len){
        auto itor = handle_map_.find(cmd);
        if(itor != handle_map_.end()){
            return itor->second(protocol_type, data, len);
        }
        return -1;
    }

    static ParseBase CreateParse(IotProtocolType protocol_type){
        if(protocol_type == IotProtocolType::IOT_PROTOCOL_TYPE_JSON){
            return JsonParse();
        }

        return ParseBase();
    }
public:

    int volume_set_handle(IotProtocolType protocol_type, const char* data, int len);

    int distribute_net_handle(IotProtocolType protocol_type, const char* data, int len);

private:
    std::map<IotCmd, std::function<int(IotProtocolType protocol_type, const char* data, int len)>> handle_map_; //协议处理函数
};

}
