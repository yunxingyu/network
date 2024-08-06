#pragma once
/**
 * @file service_handle.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief AWS 指令处理handle
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <string>

namespace Aws{

namespace Iot{

namespace AwsHandle{

// public:

int volume_set_handle(void* obj, const std::string& msg);

int voice_set_handle(void* obj, const std::string& msg);

};

}
}