
#include "map_handle.h"
#include "event_service.h"
#include "ld_log.h"
#include "dev_data_status.h"
#include <nlohmann/json.hpp>

MapHandle::MapHandle()
{

}

MapHandle::~MapHandle()
{
    
}

void MapHandle::OnInit()
{

}

int MapHandle::exec_handle(LDCtrlCmd::MappingCtrl& data)
{
    return -1;
}
