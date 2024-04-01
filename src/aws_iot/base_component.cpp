#include "base_component.h"
#include "file_utils.h"
#include "ld_log.h"
#include "shm_cfg.h"
#include <sstream>
#include <unistd.h>
BaseComponent *BaseComponent::instance = nullptr;
BaseComponent *BaseComponent::GetInstance() {
    if (instance == nullptr)
        instance = new BaseComponent();
    return instance;
}

BaseComponent::BaseComponent() {
    extern const unsigned char _binary_iot_json_start[];
    extern const unsigned char _binary_iot_json_end[];
    int32_t _binary_iot_json_size = _binary_iot_json_end - _binary_iot_json_start;
    json_root_ = cJSON_ParseWithLength((const char *)_binary_iot_json_start, _binary_iot_json_size);
    new_ctrl_msg_callback_ = NULL;
    new_ctrl_msg_callback_user_arg_ = NULL;
    response_json_ = cJSON_Parse("{\"state\":{\"reported\":{\"cmd\":\"xxxxxxxxxxxxxxxxxxxxxxx\",\"state\":0}}}");

    cmd_data_buffer_ = new char[CMD_DATA_BUF_SIZE];
    json_string_buffer_ = new char[JSON_STR_BUF_SIZE];
    cmd_ = new char[CMD_BUF_SIZE];
    max_json_string_len_ = 0;
    cmd_len_ = 0;
}

BaseComponent::~BaseComponent() {
    if (json_root_) cJSON_Delete(json_root_);
    if (json_string_buffer_ != NULL) delete[] json_string_buffer_;
    if (cmd_data_buffer_ != NULL) delete[] cmd_data_buffer_;
    if (response_json_ != NULL) cJSON_Delete(response_json_);
}

void BaseComponent::SetNewCtrlMsgCallback(int32_t (*callback)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len_), void *user_arg) {
    new_ctrl_msg_callback_ = callback;
    new_ctrl_msg_callback_user_arg_ = user_arg;
}

int32_t BaseComponent::ParseCmd(const char *cmd_json_data) {
    memset(cmd_, 0, CMD_BUF_SIZE);
    memset(cmd_data_buffer_, 0, CMD_DATA_BUF_SIZE);
    cJSON *root = cJSON_Parse((const char *)cmd_json_data);
    if (root != NULL) {
        cJSON *state = cJSON_GetObjectItem(root, "state");
        cJSON *desired = cJSON_GetObjectItem(state, "desired");
        cJSON *cmd_node = cJSON_GetObjectItem(desired, "cmd");
        cJSON *data_node = cJSON_GetObjectItem(desired, "data");
        if (cmd_node != NULL && cJSON_IsString(cmd_node)) {
            memcpy(cmd_, cmd_node->valuestring, strlen(cmd_node->valuestring));
            if (data_node) {
                if (cJSON_IsNumber(data_node)) {
                    memcpy(cmd_data_buffer_, &data_node->valueint, sizeof(int32_t));
                    cmd_len_ = sizeof(int32_t);
                } else if (cJSON_IsArray(data_node)) { //弄成通用接口，如果是还嵌套了结构体直接返回，在外面做处理
                    cJSON_PrintPreallocated(data_node, cmd_data_buffer_, CMD_DATA_BUF_SIZE, 1);
                    cmd_len_ += strlen(cmd_data_buffer_);
                } else if (cJSON_IsObject(data_node)) {
                    cJSON_PrintPreallocated(data_node, cmd_data_buffer_, CMD_DATA_BUF_SIZE, 1);
                    cmd_len_ += strlen(cmd_data_buffer_);
                } else if (cJSON_IsString(data_node)) {
                    strncpy(cmd_data_buffer_, data_node->valuestring, CMD_DATA_BUF_SIZE);
                    cmd_data_buffer_[CMD_DATA_BUF_SIZE - 1] = 0;
                    cmd_len_ = strlen(data_node->valuestring);
                } else if (cJSON_IsBool(data_node)) {
                    cmd_data_buffer_[0] = data_node->type & cJSON_True ? 1 : 0;
                    cmd_len_ = 1;
                } else {
                    LOGE("data_node type error\n");
                }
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
    cJSON *head = cJSON_CreateObject();
    if (Get("/", &node) == false) return NULL;
    if (cJSON_PrintPreallocated(node, json_string_buffer_, JSON_STR_BUF_SIZE, 0) == 0) return NULL;
    int32_t len = strlen(json_string_buffer_);
    if (len > max_json_string_len_) {
        max_json_string_len_ = len;
        LOGD("max_json_string_len_ = %d\n", max_json_string_len_);
    }
    LOGI("global_data:\n%s\n", json_string_buffer_);
    cJSON_Delete(head);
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

    // 去除字符串末尾的斜杠（如果有的话）
    if (!str.empty() && str.back() == '/') {
        str.pop_back(); // 移除最后一个字符（斜杠）
    }

    // 现在，无论原字符串是否以斜杠结尾，str都不应该以斜杠结尾
    size_t pos = str.find_last_of('/');

    if (pos != std::string::npos) {
        // 截取最后一个斜杠之后的部分
        node_str = str.substr(pos + 1);
        // LOGI("Node name: %s", node_str.c_str());
    } else {
        // 如果没有找到斜杠，说明整个字符串就是我们要找的节点名
        node_str = str;
        LOGI("Node name: %s (no slash found, assuming whole string is the node name)", node_str.c_str());
    }

    if (Get(key_path, &node) == false) return NULL;
    cJSON *data = NULL;
    if(cJSON_GetObjectItemCaseSensitive(node, node_str.c_str())==NULL){
        data = cJSON_Duplicate(node, 1); // 复制整个node对象
    }else{
        data = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(node, node_str.c_str()), 1); // 复制整个node对象
    }
    // char *a_str = NULL;
    // a_str = cJSON_Print(node);
    // printf("%s", a_str);
    // free(a_str);
    cJSON_AddItemToObject(property, node_str.c_str(),data);
    cJSON_AddItemToObject(state, "reported", property);
    cJSON_AddItemToObject(head, "state", state);
    // cJSON_AddItemReferenceToObject();
    if (cJSON_PrintPreallocated(head, json_string_buffer_, JSON_STR_BUF_SIZE, 0) == 0) return NULL;
    int32_t len = strlen(json_string_buffer_);
    if (len > max_json_string_len_) {
        max_json_string_len_ = len;
        LOGD("max_json_string_len_ = %d\n", max_json_string_len_);
    }
    // LOGD("key_path:%s\n", key_path);
    // LOGI("json_str:%s\n", json_string_buffer_);
    cJSON_Delete(head);
    return json_string_buffer_;
}