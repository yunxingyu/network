
#pragma once

#include "base_iot.h"
#include <mqtt.h>
#include "http_client.h"
#include <string>
#include <ble_client.h>
class AwsIot : public BaseIot
{
public:
    AwsIot();
    ~AwsIot();

    int32_t PostJson(const char *key_path = NULL);
    // int32_t PostJson(void);
    int32_t UploadFile(const char *file_path, const char *remote_url, const char *remote_file_name);
    int32_t UploadFile(const uint8_t *file_data, int32_t file_len, const char *remote_url, const char *remote_file_name);
    int32_t GetFile(const char *url, HttpResponse *response);
    int32_t PostFile(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response);
    int32_t BindServer(const char *sn,int32_t user_id);
    bool IsConnected();
    int32_t IotLoop();
    std::string GetSn();
    int32_t UploadFile(void);
    void Start();
    void Init();
    void Stop();

private:
    std::string sn_;

    struct mqtt_client mqtt_client_;
    void *mqtt_sockfd_;
    bool mqtt_connected_;
    uint8_t * mqtt_send_buf_;
    uint8_t * mqtt_recv_buf_;
    std::string mqtt_host_;
    std::string mqtt_port_;
    std::string mqtt_ca_file_;
    std::string mqtt_cert_file_;
    std::string mqtt_key_file_;
    std::string mqtt_servcie_topic_;
    std::string mqtt_property_topic_;
    char *global_post_buf;

    // char *json_string_buffer_, *cmd_data_buffer_;
    // int32_t max_json_string_len_;

    //cJSON *response_json_;
    static void PublishResponse(void** client_status, struct mqtt_response_publish *published);
    static void MqttReconnect(struct mqtt_client* client, void **reconnect_state_vptr);
    void Connect2AP(const char *ssid, const char *psw);
    void Connect2AP();
    /**
     * @brief 发送文件到S3
     * @param file_name   文件名，会发送到/map的地址
     * @param json_to_str
     * @param g_upload
     * @param len
     */
    
   // int32_t PostFileToS3(char *file_name, char *json_to_str(void), s_upload_t *g_upload, uint32_t len);
    HttpRequest http_request_;
}; 