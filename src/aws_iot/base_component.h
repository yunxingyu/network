
#pragma once
#include "inttypes.h"
#include "json_keypath.h"
#define JSON_STR_BUF_SIZE (16 * 1024)
#define CMD_DATA_BUF_SIZE 1024
#define CMD_BUF_SIZE 1024

#define BASECOMPONENT BaseComponent::GetInstance()
class BaseComponent :public JsonKeyPath{
public:
    BaseComponent();
    ~BaseComponent();
    static BaseComponent *GetInstance();
    //局部发送
    char *PropertyToJson(const char *key_path);
    //全局发送
    char *PropertyToJson(void);
    void SetNewCtrlMsgCallback(int32_t (*callback)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len), void *user_arg = NULL);
    int32_t ParseCmd(const char *cmd_json_data);
    char *json_string_buffer_, *cmd_data_buffer_, *cmd_;
    int32_t max_json_string_len_;
    cJSON *response_json_;
    int32_t cmd_len_;


    int32_t (*new_ctrl_msg_callback_)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len);
    void *new_ctrl_msg_callback_user_arg_;
private:
    static BaseComponent *instance;
};
