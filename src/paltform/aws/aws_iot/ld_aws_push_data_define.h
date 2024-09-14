#pragma once

#include <string>
#include <nlohmann/json.hpp>

namespace LdAwsPushData
{

enum class EU_CtrlCmd
{
    MAPPING_CLOSED, //路径闭合
};
NLOHMANN_JSON_SERIALIZE_ENUM(EU_CtrlCmd, {
    {EU_CtrlCmd::MAPPING_CLOSED, "mapping_closed"}
})

struct DataInfo
{
    EU_CtrlCmd cmd;
    int code;
    nlohmann::json data;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(DataInfo, cmd, code, data)


    
}