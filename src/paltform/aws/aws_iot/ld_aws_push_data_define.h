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

/**
 * @brief 外部调用发送数据 定义
 */
struct DataInfo
{
    EU_CtrlCmd cmd;  //数据类型
    int code;        //错误码 0-成功 非0-失败
    nlohmann::json data; //数据内容
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(DataInfo, cmd, code, data)


    
}