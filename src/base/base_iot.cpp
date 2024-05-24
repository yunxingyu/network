
#include <fstream>
#include <iostream>
#include <stdlib.h>
#include <string.h>

#include "base_iot.h"
#include "default_config.h"
#include "file_utils.h"
#include "ld_log.h"

BaseIot::BaseIot() {
    // 在CMAKE中使用objcopy将iot.json生成并链接的变量
    // extern const unsigned char _binary_iot_json_start[]; 
    // extern const unsigned char _binary_iot_json_end[];
    // int32_t _binary_iot_json_size = _binary_iot_json_end - _binary_iot_json_start;
    // json_root_ = cJSON_ParseWithLength((const char *)_binary_iot_json_start, _binary_iot_json_size);
    // new_ctrl_msg_callback_ = NULL;
    // new_ctrl_msg_callback_user_arg_ = NULL;
}

BaseIot::~BaseIot() {
   // if (json_root_) cJSON_Delete(json_root_);
}

// void BaseIot::SetNewCtrlMsgCallback(int32_t (*callback)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len), void *user_arg) {
//     new_ctrl_msg_callback_ = callback;
//     new_ctrl_msg_callback_user_arg_ = user_arg;
// }
