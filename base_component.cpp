#include "base_component.h"
#include "file_utils.h"
#include "ld_log.h"
#include "shm_cfg.h"
#include <sstream>
#include <unistd.h>
#define JSON_STR_BUF_SIZE (16 * 1024)
#define CMD_DATA_BUF_SIZE 1024
BaseComponent::BaseComponent() {
    extern const unsigned char _binary_iot_json_start[];
    extern const unsigned char _binary_iot_json_end[];
    int32_t _binary_iot_json_size = _binary_iot_json_end - _binary_iot_json_start;
    json_root_ = cJSON_ParseWithLength((const char *)_binary_iot_json_start, _binary_iot_json_size);
    new_ctrl_msg_callback_ = NULL;
    new_ctrl_msg_callback_user_arg_ = NULL;
    response_json_ = cJSON_Parse("{\"cmd\":\"xxxxxxxxxxxxxxxx\",\"state\":0}");
    ;
    cmd_data_buffer_ = new char[CMD_DATA_BUF_SIZE];
    json_string_buffer_ = new char[JSON_STR_BUF_SIZE];
    cmd_ = new char[100];
    max_json_string_len_ = 0;
}

BaseComponent::~BaseComponent() {
    if (json_string_buffer_ != NULL) delete[] json_string_buffer_;
    if (cmd_data_buffer_ != NULL) delete[] cmd_data_buffer_;
    if (response_json_ != NULL) cJSON_Delete(response_json_);
}

void BaseComponent::SetNewCtrlMsgCallback(int32_t (*callback)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len), void *user_arg) {
    new_ctrl_msg_callback_ = callback;
    new_ctrl_msg_callback_user_arg_ = user_arg;
}

int32_t BaseComponent::ParseCmd(const char *cmd_json_data, char *cmd, char *cmd_data_buffer, uint32_t *cmd_data_len) {
    cJSON *root = cJSON_Parse((const char *)cmd_json_data);
    char *str = cJSON_Print(root);
    printf("json_str:%s", str);
    if (root != NULL) {
        cJSON *cmd_node = cJSON_GetObjectItem(root, "cmd");
        cJSON *data_node = cJSON_GetObjectItem(root, "data");
        if (cmd_node != NULL && cJSON_IsString(cmd_node)) {
            int32_t cmd_len = 0;
            memcpy(cmd, cmd_node->valuestring, strlen(cmd_node->valuestring));
            printf("cmd::%s %p\n", cmd,cmd);
            if (data_node) {
                if (cJSON_IsNumber(data_node)) {
                    memcpy(cmd_data_buffer, &data_node->valueint, sizeof(int32_t));
                    cmd_len = sizeof(int32_t);
                } else if (cJSON_IsArray(data_node)) {
                    cJSON *item = NULL;
                    int32_t *int32_ptr = (int32_t *)cmd_data_buffer;
                    char *char_ptr = cmd_data_buffer;
                    cJSON_ArrayForEach(item, data_node) {
                        if (cJSON_IsNumber(item)) {
                            if ((cmd_len + sizeof(int32_t)) >= CMD_DATA_BUF_SIZE) break;
                            *int32_ptr++ = item->valueint;
                            cmd_len += sizeof(int32_t);
                        } else if (cJSON_IsString(item)) {
                            int str_len = strlen(item->valuestring) + 1;
                            if ((cmd_len + str_len) >= CMD_DATA_BUF_SIZE) break;
                            memcpy(char_ptr, &item->valuestring, str_len);
                            char_ptr += str_len;
                            cmd_len += str_len;
                        } else if (cJSON_IsBool(item)) {
                            if ((cmd_len + 1) >= CMD_DATA_BUF_SIZE) break;
                            *char_ptr++ = item->type & cJSON_True ? 1 : 0;
                            cmd_len += 1;
                        }
                    }
                } else if (cJSON_IsString(data_node)) {
                    strncpy(cmd_data_buffer, data_node->valuestring, CMD_DATA_BUF_SIZE);
                    cmd_data_buffer[CMD_DATA_BUF_SIZE - 1] = 0;
                    cmd_len = strlen(data_node->valuestring);
                } else if (cJSON_IsBool(data_node)) {
                    cmd_data_buffer[0] = data_node->type & cJSON_True ? 1 : 0;
                    cmd_len = 1;
                } else {
                    LOGE("data_node type error\n");
                }
                *cmd_data_len = cmd_len;
            }
            cJSON_Delete(root);
            return 0;
        }
        cJSON_Delete(root);
        return -1;
    }
    return -2;
}
char *BaseComponent::PropertyToJson(void) {
    cJSON *node = NULL;
    if (Get("/", &node) == false) return NULL;
    printf("get json success");
    if (cJSON_PrintPreallocated(node, json_string_buffer_, JSON_STR_BUF_SIZE, 0) == 0) return NULL;
    printf("cjson_printf success");
    int32_t len = strlen(json_string_buffer_);
    if (len > max_json_string_len_) {
        max_json_string_len_ = len;
        LOGD("max_json_string_len_ = %d\n", max_json_string_len_);
    }
    printf("global_data:\n%s\n", json_string_buffer_);
    return json_string_buffer_;
}
char *BaseComponent::PropertyToJson(const char *key_path) {
    cJSON *node = NULL;
    cJSON *head = cJSON_CreateObject();
    cJSON *state = cJSON_CreateObject();
    cJSON *property = cJSON_CreateObject();
    // 将char*转换为std::string
    std::string str(key_path);
    std::string node_str;
    // 使用find_last_of找到最后一个'/'的位置
    size_t pos = str.find_last_of('/');

    // 检查是否找到了'/'
    if (pos != std::string::npos) {
        // 使用substr从最后一个'/'之后开始截取字符串，直到末尾
        node_str = str.substr(pos + 1);
        LOGI("node/:%s ", node_str.c_str());
    } else {
        LOGI("rssi not found");
    }

    if (Get(key_path, &node) == false) return NULL;

    char *print_str = NULL;
    // print_str = cJSON_Print(node);
    // printf("property:%s", print_str);
    cJSON_AddItemToObject(property, node_str.c_str(), cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(node, node_str.c_str()), 0));
    cJSON_AddItemToObject(state, "reported", property);
    cJSON_AddItemToObject(head, "state", state);
    // cJSON_AddItemReferenceToObject();
    if (cJSON_PrintPreallocated(head, json_string_buffer_, JSON_STR_BUF_SIZE, 0) == 0) return NULL;
    int32_t len = strlen(json_string_buffer_);
    if (len > max_json_string_len_) {
        max_json_string_len_ = len;
        LOGD("max_json_string_len_ = %d\n", max_json_string_len_);
    }
    LOGD("key_path:%s\n", key_path);
    printf("json_str:%s\n", json_string_buffer_);
    cJSON_Delete(head);
    free(print_str);
    return json_string_buffer_;
}