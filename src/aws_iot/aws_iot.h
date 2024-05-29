
#pragma once

#include "base_iot.h"
#include "http_client.h"
#include <semaphore.h>
#include <ble_client.h>
#include <map>
#include <mqtt.h>
#include <string>
#include <vector>
#include <thread>
#define OTA_FILE_DEST_PATH "/tmp/mowpack_tmp/mowpack_all.bin"
#define VOICE_PACK_DEST_PATH "/tmp/mowpack_tmp/voice_pack.bin"
// #define PREFIX "http://192.168.160.69:19881"
#define PREFIX "http://61.144.189.143:21489"    // 后台支持产测的域名
#define METHOD_POST 1
#define METHOD_GET 2 
typedef enum {
    HTTP_NULL=0,
    POST_SUCCESS=1,
    DOWNLOAD_SUCCESS,
    HTTP_ERR = -1
} http_status;
typedef struct {
    std::string data;             // 下载的预链接
    std::string filename;
    std::string key;              // 文件的路径
    std::string policy;           // 预签名权限
    std::string x_amz_algorithm;  // 固定为"AWS4-HMAC-SHA256"
    std::string x_amz_credential; // AWSAccessKeyId/"YYYYMMDD"/region/service(s3)/aws4_request
    std::string x_amz_date;       // 请求时间戳
    std::string x_amz_signature;  // HMAC-SHA256 signing key = HMAC-SHA256(HMAC-SHA256(HMAC-SHA256(HMAC-SHA256("AWS4" + "<YourSecretAccessKey>","20130524"),"us-east-1"),"s3"),"aws4_request")
    std::string url;
} s3_rest_signature_v4;

typedef struct {
    std::string bucket_name;                        // 桶名
    std::string access_key_id;                      // 密钥id
    std::string dir;                                // STS权限目录
    std::map<std::string, std::string> target_path; // STS权限目录对应
    std::string secret_access_key;                  // 密钥
    std::string session_token;                      // 临时token
} s3_sts_s;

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
    int32_t PutFile(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response);
    int32_t BindServer(const char *sn,int32_t user_id);
    bool IsConnected();
    void SetConnected(bool status);
    int32_t IotLoop();
    std::string GetSn();
    int32_t HandleFile(const char *filename, const char *category, int32_t method, const uint8_t *data, uint32_t data_len);
    void Start();
    void Init();
    void Stop();

private:
    std::string sn_="";

    struct mqtt_client mqtt_client_;
    void *mqtt_sockfd_ = NULL;
    bool mqtt_connected_ = false;
    uint8_t * mqtt_send_buf_;
    uint8_t * mqtt_recv_buf_;
    std::string mqtt_host_;
    std::string mqtt_port_;
    std::string mqtt_ca_file_;
    std::string mqtt_cert_file_;
    std::string mqtt_key_file_;
    std::string mqtt_servcie_topic_;
    std::string mqtt_property_topic_;
    std::string url_prefix_ = PREFIX;
    char *global_post_buf = NULL;
    std::string download_file_dest_path = "";
    std::string download_file_category = "";
    std::string download_file_md5 = "";
    // char *json_string_buffer_, *cmd_data_buffer_;
    // int32_t max_json_string_len_;

    //cJSON *response_json_;
    static void PublishResponse(void** client_status, struct mqtt_response_publish *published);
    static void MqttReconnect(struct mqtt_client* client, void **reconnect_state_vptr);
    static void ResponseJson(void *param);
    static int32_t DownloadFile(const char *remote_url, const char *dest_path, const char *category, const char *md5);
    int32_t PresignUrl(const char *filename, const char *category, const char *sub_category, uint32_t method);
    int32_t PresignStsUrl(void);
    std::string CombinedData(const uint8_t *data, uint32_t data_len);
    int32_t AwsStsPut(const char *category, const char *dest_path, const uint8_t *data, uint32_t data_len,HttpResponse *response);
    void Connect2AP(const char *ssid, const char *psw);
    void Connect2AP();
    std::thread mAwsIotResponseThread;
    bool mAwsIotResponseThreadRunning{false};
    sem_t sem;
    /**
     * @brief 发送文件到S3
     * @param file_name   文件名，会发送到/map的地址
     * @param json_to_str
     * @param g_upload
     * @param len
     */
    
   // int32_t PostFileToS3(char *file_name, char *json_to_str(void), s_upload_t *g_upload, uint32_t len);
    s3_rest_signature_v4 s3_param;
    struct s3_sts_total_s {
        uint64_t expiration_time;
        int32_t expiration;      // 有效时长单位s
        std::string region_id;   // 区域
        std::string endpoint;    // endpoint
        s3_sts_s device_sts_;
        s3_sts_s log_sts_;
    } s3_sts_total={0};

    HttpRequest http_request_;
}; 