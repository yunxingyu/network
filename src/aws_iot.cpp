
#include "aws_iot.h"
#include "file_utils.h"
#include "ld_log.h"
#include "shm_cfg.h"
#include <sstream>
#include <unistd.h>

#include "http_client.h"
#include "openssl_socket.h"
#define MQTT_BUF_SIZE (4 * 1024)
#define JSON_STR_BUF_SIZE (16 * 1024)
#define CMD_DATA_BUF_SIZE 1024

AwsIot::AwsIot() {

    ShmCfg shm_cfg;
    sn_ = shm_cfg.GetString("sn", "c202306080000001");
    mqtt_host_ = shm_cfg.GetString("aws_iot_host", "a2bhy9nr7jkgaj-ats.iot.us-east-1.amazonaws.com");
    mqtt_port_ = shm_cfg.GetString("aws_iot_port", "8883");    
    mqtt_ca_file_ = FileUtils::GetCurAppPath() + shm_cfg.GetString("aws_iot_ca_file", "certs/aws_mqtt.ca");
    mqtt_cert_file_ = FileUtils::GetCurAppPath() + shm_cfg.GetString("aws_iot_cert_file", "certs/aws_mqtt.cert");
    mqtt_key_file_ = FileUtils::GetCurAppPath() + shm_cfg.GetString("aws_iot_key_file", "certs/aws_mqtt.key");

    mqtt_servcie_topic_ = "$aws/things/c202306080000001/shadow/name/service/update";
    LOGI("sn:%s\n", sn_.c_str());
    /* Load OpenSSL */
    SSL_load_error_strings();
    ERR_load_BIO_strings();
    OpenSSL_add_all_algorithms();
    SSL_library_init();

    mqtt_send_buf_ = new uint8_t[MQTT_BUF_SIZE];
    mqtt_recv_buf_ = new uint8_t[MQTT_BUF_SIZE];
    mqtt_client_.publish_response_callback_state = this;
    

    response_json_ = cJSON_Parse("{\"cmd\":\"xxxxxxxxxxxxxxxx\",\"state\":0}");;
    cmd_data_buffer_ = new char[CMD_DATA_BUF_SIZE];
    json_string_buffer_ = new char[JSON_STR_BUF_SIZE];
    max_json_string_len_ = 0;

    http_request_.AddHeader("Content-Type:application/octet-stream");
}

AwsIot::~AwsIot() {
    if (mqtt_sockfd_ != NULL) BIO_free_all((BIO *)mqtt_sockfd_);
    if (mqtt_send_buf_ != NULL) delete[] mqtt_send_buf_;
    if (mqtt_recv_buf_ != NULL) delete[] mqtt_recv_buf_;
    if (json_string_buffer_ != NULL) delete[] json_string_buffer_;
    if (cmd_data_buffer_ != NULL) delete[] cmd_data_buffer_;
    if (response_json_ != NULL) cJSON_Delete(response_json_);
}
void AwsIot::Init(){

}
void AwsIot::Start(){
    mqtt_init_reconnect(&mqtt_client_, MqttReconnect, this, PublishResponse);
}
void AwsIot::Stop(){

}

void AwsIot::MqttReconnect(mqtt_client *client, void **reconnect_state_vptr) {
    AwsIot *iot = *((AwsIot **)reconnect_state_vptr);
    iot->mqtt_connected_ = false;
    if (client->error != MQTT_ERROR_INITIAL_RECONNECT) {
        LOGW("MqttReconnect: reconnecting to %s:%s\n", iot->mqtt_host_.c_str(), iot->mqtt_port_.c_str());
        BIO_free_all(client->socketfd);
    }
    if (client->error != MQTT_ERROR_INITIAL_RECONNECT)
        LOGE("MqttReconnect: called while client was in error state \"%s\"\n", mqtt_error_str(client->error));

    SSL_CTX *ssl_ctx;
    BIO *sockfd;
    open_nb_socket(&sockfd, &ssl_ctx, iot->mqtt_host_.c_str(), iot->mqtt_port_.c_str(),
                   iot->mqtt_ca_file_.c_str(), iot->mqtt_cert_file_.c_str(), iot->mqtt_key_file_.c_str());

    if (sockfd == NULL) {
        LOGE("Failed to open ssl socket");
        return;
    }
    iot->mqtt_sockfd_ = sockfd;

    mqtt_reinit(client, (mqtt_pal_socket_handle)iot->mqtt_sockfd_,
                iot->mqtt_send_buf_, MQTT_BUF_SIZE,
                iot->mqtt_recv_buf_, MQTT_BUF_SIZE);

    const char *client_id = NULL;
    uint8_t connect_flags = MQTT_CONNECT_CLEAN_SESSION;
    if (MQTT_OK == mqtt_connect(client, client_id, NULL, NULL, 0, NULL, NULL, connect_flags, 400))
        iot->mqtt_connected_ = true;
    mqtt_subscribe(client, iot->mqtt_servcie_topic_.c_str(), 0);
}

void AwsIot::PublishResponse(void **client_iot, mqtt_response_publish *published) {
    AwsIot *iot = *((AwsIot **)client_iot);
    LOGD("MQTT Rx: %s\n", published->application_message);
    if (published->application_message && iot->new_ctrl_msg_callback_) { // need callback and has message
        cJSON *root = cJSON_Parse((const char *)published->application_message);
        if (root != NULL) {
            cJSON *cmd_node = cJSON_GetObjectItem(root, "cmd");
            cJSON *data_node = cJSON_GetObjectItem(root, "data");
            if(cmd_node != NULL && cJSON_IsString(cmd_node)){
                int32_t cmd_len = 0;
                const char *cmd = cmd_node->valuestring;
                if(data_node) {
                    if(cJSON_IsNumber(data_node)) {
                        memcpy(iot->cmd_data_buffer_, &data_node->valueint, sizeof(int32_t));
                        cmd_len = sizeof(int32_t);
                    } else if(cJSON_IsArray(data_node)) {
                        cJSON *item = NULL;
                        int32_t *int32_ptr = (int32_t *)iot->cmd_data_buffer_;
                        char *char_ptr = iot->cmd_data_buffer_;
                        cJSON_ArrayForEach(item, data_node) {
                            if(cJSON_IsNumber(item)) {
                                if((cmd_len + sizeof(int32_t)) >= CMD_DATA_BUF_SIZE) break;
                                *int32_ptr++ = item->valueint;
                                cmd_len += sizeof(int32_t);
                            }else if(cJSON_IsString(item)){
                                int str_len = strlen(item->valuestring) + 1;
                                if((cmd_len + str_len) >= CMD_DATA_BUF_SIZE) break;
                                memcpy(char_ptr, &item->valuestring, str_len);
                                char_ptr += str_len;
                                cmd_len += str_len;
                            }else if (cJSON_IsBool(item)){
                                if((cmd_len + 1) >= CMD_DATA_BUF_SIZE) break;
                                *char_ptr++ = item->type & cJSON_True ? 1 : 0;
                                cmd_len += 1;
                            }
                        }
                    } else if(cJSON_IsString(data_node)) {
                        strncpy(iot->cmd_data_buffer_, data_node->valuestring, CMD_DATA_BUF_SIZE);
                        iot->cmd_data_buffer_[CMD_DATA_BUF_SIZE - 1] = 0;
                        cmd_len = strlen(data_node->valuestring);
                    } else if(cJSON_IsBool(data_node)) {
                        iot->cmd_data_buffer_[0] = data_node->type & cJSON_True ? 1 : 0;
                        cmd_len = 1;
                    } else {
                        LOGE("data_node type error\n");
                    }
                }
                int32_t status = iot->new_ctrl_msg_callback_(iot->new_ctrl_msg_callback_user_arg_, cmd, iot->cmd_data_buffer_, cmd_len);
                // send response
                cJSON *res_cmd_node = cJSON_GetObjectItem(iot->response_json_, "cmd");
                cJSON *res_state_node = cJSON_GetObjectItem(iot->response_json_, "state");
                cJSON_SetValuestring(res_cmd_node, cmd);
                cJSON_SetNumberValue(res_state_node, status);
                if (cJSON_PrintPreallocated(iot->response_json_, (char *)iot->cmd_data_buffer_, CMD_DATA_BUF_SIZE, 0)){
                    mqtt_publish(&iot->mqtt_client_, iot->mqtt_servcie_topic_.c_str(), iot->cmd_data_buffer_, strlen(iot->cmd_data_buffer_), 0);
                }
            }
            cJSON_Delete(root);
        }
    }
}

bool AwsIot::IsConnected() {
    return mqtt_connected_;
}
int32_t AwsIot::PostJson(const char *key_path,bool global){
    cJSON *node = NULL;
    cJSON *head = cJSON_CreateObject();
    cJSON *state = cJSON_CreateObject();
    if(Get(key_path, &node) == false) return -1;
    cJSON_AddItemToObject(state, "reported", node);
    cJSON_AddItemToObject(head, "state", state);
    if(cJSON_PrintPreallocated(head, json_string_buffer_, JSON_STR_BUF_SIZE, 0) == 0) return -2;
    int32_t len = strlen(json_string_buffer_);
    if(len > max_json_string_len_) {
        max_json_string_len_ = len;
        LOGD("max_json_string_len_ = %d\n", max_json_string_len_);
    }
    LOGD("%s", key_path);
    printf("%s", json_string_buffer_);
    LOGD("%s", mqtt_servcie_topic_.c_str());
    
    //MQTTErrors ret = mqtt_publish(&mqtt_client_, mqtt_servcie_topic_.c_str(), json_string_buffer_, len, 0);
    //if (ret != MQTT_OK) return -3;
    return 0;
}
int32_t AwsIot::PostJson(const char *key_path) {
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

    if(Get(key_path, &node) == false) return -1;

    char *print_str = NULL;
    // print_str = cJSON_Print(node);
    // printf("property:%s", print_str);
    cJSON_AddItemToObject(property, node_str.c_str(), cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(node, node_str.c_str()),0));
    cJSON_AddItemToObject(state, "reported", property);
    cJSON_AddItemToObject(head, "state", state);
    // cJSON_AddItemReferenceToObject();
    if (cJSON_PrintPreallocated(head, json_string_buffer_, JSON_STR_BUF_SIZE, 0) == 0) return -2;
    int32_t len = strlen(json_string_buffer_);
    if(len > max_json_string_len_) {
        max_json_string_len_ = len;
        LOGD("max_json_string_len_ = %d\n", max_json_string_len_);
    }
    LOGD("key_path:%s\n", key_path);
    printf("json_str:%s\n", json_string_buffer_);
    // LOGD("%s", mqtt_servcie_topic_.c_str());

    // MQTTErrors ret = mqtt_publish(&mqtt_client_, mqtt_servcie_topic_.c_str(), json_string_buffer_, len, 0);
    // if(ret != MQTT_OK) return -3;
    cJSON_Delete(head);
    free(print_str);
    return 0;
}

int32_t AwsIot::UploadFile(const char *file_path, const char *remote_url, const char *remote_file_name) {
    http_request_.Upload(remote_url, file_path, NULL, NULL);
    return 0;
}

int32_t AwsIot::UploadFile(const uint8_t *file_data, int32_t file_len, const char *remote_url, const char *remote_file_name) {
    http_request_.Upload(remote_url, file_data, file_len, remote_file_name, NULL, NULL);
    return 0;
}
int32_t AwsIot::GetFile(const char *url, HttpResponse *response){
    http_request_.Get(url,response);
    return 0;
}
int32_t AwsIot::PostFile(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response){
    http_request_.Post(url, data, data_size, response);
    return 0;
}
int32_t AwsIot::IotLoop() {
    MQTTErrors ret = mqtt_sync(&mqtt_client_);
    return (int32_t)ret;
}
// void AwsIot::Connect2AP(){
//     WIFICONFIG->Connect2Ap();
// }
// void AwsIot::Connect2AP(const char* ssid,const char* psw) {
//     WIFICONFIG->Connect2Ap(ssid, psw);
// }
int32_t AwsIot::BindServer(const char *sn, int32_t user_id) {
    int32_t send_ret = -1;
    std::ostringstream oss;
    oss << "{\"sn\":\"" << sn << "\",\"user_id\":" << user_id << "}";
    std::string strJsonData = oss.str();
    LOGD("%s\n", strJsonData.c_str());
    HttpResponse response;
    this->PostFile("http://192.168.160.69:19880/api/dev/device/bind", (uint8_t *)strJsonData.c_str(), strJsonData.size(), &response);
    LOGI("body:%s\n", response.body.c_str());
    for (const auto &header : response.headers) {
        LOGI("header:%s", header.c_str());
    }
    cJSON *rec_json = cJSON_Parse((const char *)response.body.c_str());
    if (rec_json == NULL) {
        LOGI("recv json data is null\n");
    } else {
        cJSON *cjson_state2 = cJSON_GetObjectItem(rec_json, "msg");
        if (cjson_state2 == NULL) {
            LOGI("get msg is null\n");
        } else {
            if (strcmp(cjson_state2->valuestring, "success") == 0) {
                send_ret = 1;
            } else {
                cJSON *bind_code = cJSON_GetObjectItem(rec_json, "code");
                if (bind_code == NULL) {
                    LOGI("get code is null\n");
                } else {
                    send_ret = bind_code->valueint;
                }
                if (rec_json != NULL)
                    cJSON_Delete(rec_json);
            }
        }
    }
    return send_ret;
}
std::string AwsIot::GetSn(void) {
    return sn_;
}