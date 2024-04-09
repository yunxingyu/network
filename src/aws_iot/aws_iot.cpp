
#include "aws_iot.h"
#include "file_utils.h"
#include "ld_log.h"
#include "shm_cfg.h"
#include <sstream>
#include <unistd.h>

#include "base_component.h"
#include "http_client.h"
#include "jsoncpp/json/json.h"
#include "openssl_socket.h"
#define MQTT_BUF_SIZE (4 * 1024)


void InitTls(const char* file_path,const char* key){
    FILE *file = fopen(file_path, "r");
    if (file == nullptr) {
        // 如果文件不存在，创建文件并写入字符串
        file = fopen(file_path, "w");
        if (file != nullptr) {
            fputs(key, file);
            fclose(file);
            LOGI("has writed\n");
        } else {
            perror("Error opening file"); // 打印一个描述错误的消息 
            LOGI("error\n");
        }
    } else {
        // 如果文件已打开，则关闭它
        fclose(file);
    }
}

AwsIot::AwsIot() {
    //url_prefix_ = "https://api.anthbot.com";
    url_prefix_ = "http://192.168.160.69:19881";
    ShmCfg shm_cfg;
    sn_ = "c202306080000001";
    //shm_cfg.GetString("sn", "c202306080000001");
    mqtt_host_ = shm_cfg.GetString("aws_iot_host", "a2bhy9nr7jkgaj-ats.iot.us-east-1.amazonaws.com");
    mqtt_port_ = shm_cfg.GetString("aws_iot_port", "8883");    
    mqtt_ca_file_ = FileUtils::GetCurAppPath() + shm_cfg.GetString("aws_iot_ca_file", "certs/aws_mqtt.ca");
    mqtt_cert_file_ = FileUtils::GetCurAppPath() + shm_cfg.GetString("aws_iot_cert_file", "certs/aws_mqtt.cert");
    mqtt_key_file_ = FileUtils::GetCurAppPath() + shm_cfg.GetString("aws_iot_key_file", "certs/aws_mqtt.key");
    const char *mqtt_ca = "-----BEGIN CERTIFICATE-----\n\
MIIDQTCCAimgAwIBAgITBmyfz5m/jAo54vB4ikPmljZbyjANBgkqhkiG9w0BAQsF\n\
ADA5MQswCQYDVQQGEwJVUzEPMA0GA1UEChMGQW1hem9uMRkwFwYDVQQDExBBbWF6\n\
b24gUm9vdCBDQSAxMB4XDTE1MDUyNjAwMDAwMFoXDTM4MDExNzAwMDAwMFowOTEL\n\
MAkGA1UEBhMCVVMxDzANBgNVBAoTBkFtYXpvbjEZMBcGA1UEAxMQQW1hem9uIFJv\n\
b3QgQ0EgMTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBALJ4gHHKeNXj\n\
ca9HgFB0fW7Y14h29Jlo91ghYPl0hAEvrAIthtOgQ3pOsqTQNroBvo3bSMgHFzZM\n\
9O6II8c+6zf1tRn4SWiw3te5djgdYZ6k/oI2peVKVuRF4fn9tBb6dNqcmzU5L/qw\n\
IFAGbHrQgLKm+a/sRxmPUDgH3KKHOVj4utWp+UhnMJbulHheb4mjUcAwhmahRWa6\n\
VOujw5H5SNz/0egwLX0tdHA114gk957EWW67c4cX8jJGKLhD+rcdqsq08p8kDi1L\n\
93FcXmn/6pUCyziKrlA4b9v7LWIbxcceVOF34GfID5yHI9Y/QCB/IIDEgEw+OyQm\n\
jgSubJrIqg0CAwEAAaNCMEAwDwYDVR0TAQH/BAUwAwEB/zAOBgNVHQ8BAf8EBAMC\n\
AYYwHQYDVR0OBBYEFIQYzIU07LwMlJQuCFmcx7IQTgoIMA0GCSqGSIb3DQEBCwUA\n\
A4IBAQCY8jdaQZChGsV2USggNiMOruYou6r4lK5IpDB/G/wkjUu0yKGX9rbxenDI\n\
U5PMCCjjmCXPI6T53iHTfIUJrU6adTrCC2qJeHZERxhlbI1Bjjt/msv0tadQ1wUs\n\
N+gDS63pYaACbvXy8MWy7Vu33PqUXHeeE6V/Uq2V8viTO96LXFvKWlJbYK8U90vv\n\
o/ufQJVtMVT8QtPHRh8jrdkPSHCa2XV4cdFyQzR1bldZwgJcJmApzyMZFo6IQ6XU\n\
5MsI+yMRQ+hDKXJioaldXgjUkK642M4UwtBV8ob2xJNDd2ZhwLnoQdeXeGADbkpy\n\
rqXRfboQnoZsG4q5WTP468SQvvG5\n\
-----END CERTIFICATE-----\n";
    const char *mqtt_cert = "-----BEGIN CERTIFICATE-----\n\
MIIDWTCCAkGgAwIBAgIUaI8CdIAE5Ky+Iou82d1davjnhZcwDQYJKoZIhvcNAQEL\n\
BQAwTTFLMEkGA1UECwxCQW1hem9uIFdlYiBTZXJ2aWNlcyBPPUFtYXpvbi5jb20g\n\
SW5jLiBMPVNlYXR0bGUgU1Q9V2FzaGluZ3RvbiBDPVVTMB4XDTIzMDQyNTAzNTIw\n\
MFoXDTQ5MTIzMTIzNTk1OVowHjEcMBoGA1UEAwwTQVdTIElvVCBDZXJ0aWZpY2F0\n\
ZTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBAMKCiOJi6vFHaiagBlIG\n\
hb/ljFugJONWld/uRzZS/0p+8RkTZp65pPXzc1dojPszIDa+OAb5wIc6fd+zXUvp\n\
PeLB3sauQaP3iUOcrTaD4RV+zyavkuKpQg5f46nig8eG8ePADBfNN0uKAqNxfWV2\n\
+iq2xZrm9NpGumRC2+f8sVgQVnjDe8W3UDVULzCIncDeoNfLgKS5Hr2OhuNHjydh\n\
KuwB59tRR0xyxIGXwOJSVrCqLKFP2HGI9MXouJ2nVQyB1GhuSA98hI4jgTObf2JG\n\
6CL3a2sZsap7fd6Ddb8HQ5kxFXVrlrEwzNr+hxCkxRBg1LiuhT9d7gRspsZ3CdWi\n\
E/0CAwEAAaNgMF4wHwYDVR0jBBgwFoAUw4kPi/vbhkMj9tLqe1gsSXHlDsYwHQYD\n\
VR0OBBYEFDhzwF9uogDinKhFoQLw4SOQbPhIMAwGA1UdEwEB/wQCMAAwDgYDVR0P\n\
AQH/BAQDAgeAMA0GCSqGSIb3DQEBCwUAA4IBAQDMm7hTvs0SmPV+UOKPSxy57Pvi\n\
ZQEHjl1wX5ZpzUuhQra08rAH2xhoVnxSHcPOocxtD9Di+EKCKXC0F/UltPm+Ek/N\n\
wxc+shfKUPbRJrAl/EVyx9rK/2mlrKYjJ3I1iISg6QLNyhqFti+KSoZbcFO3pbXN\n\
nA8AL0EzpJgouQYIvd66ZDUI6hWXZ/LPkt0kZru0YZ37pGKdQjgwqs+U/kGhxaOK\n\
jXGoobJ884hfyoQfw3cs5sAQ/aVk9/L9wBq9SR4aWOLl14PGHhy9eU7prJbZcf58\n\
UIBTdm6RQ4hQE9fqJJGrzJzVEZ2ag/1J7TDKZh8xuOn6mzuvE/1lNq90T/qi\n\
-----END CERTIFICATE-----\n";
    const char *mqtt_key = "-----BEGIN RSA PRIVATE KEY-----\n\
MIIEpgIBAAKCAQEAwoKI4mLq8UdqJqAGUgaFv+WMW6Ak41aV3+5HNlL/Sn7xGRNm\n\
nrmk9fNzV2iM+zMgNr44BvnAhzp937NdS+k94sHexq5Bo/eJQ5ytNoPhFX7PJq+S\n\
4qlCDl/jqeKDx4bx48AMF803S4oCo3F9ZXb6KrbFmub02ka6ZELb5/yxWBBWeMN7\n\
xbdQNVQvMIidwN6g18uApLkevY6G40ePJ2Eq7AHn21FHTHLEgZfA4lJWsKosoU/Y\n\
cYj0xei4nadVDIHUaG5ID3yEjiOBM5t/YkboIvdraxmxqnt93oN1vwdDmTEVdWuW\n\
sTDM2v6HEKTFEGDUuK6FP13uBGymxncJ1aIT/QIDAQABAoIBAQDAOX6LtFQZNIls\n\
OJNmdrmxZmpqln4+CXC+R94qiqVu+rrMHEc7L54dzoU7acCB9Amu8BewlRu2yJBj\n\
BgB6p7uYIB5IXSfToisOHYV0rapAsvyHb9YKmFkGma8FUi0Hf44HlOCemRk/Vtm6\n\
qsrQ/l7G3a+1oO9z05gaw5RN1IVyz6AZcP5Jgs7fTgYvG8x3MXxqHdg7ZMcwYRxW\n\
eZbFZdfbyBe2Dyjh2cXOkQnbZEPSJ/4KiXe1jREvwve3qBgChNfY2gUKNOiXIxDA\n\
50D7al/WH0JUFtzWVb1KzC2nZjPtaVVZObIuKi4urfEK0BT+6XF6hid3PBnMZm4W\n\
r1IbsAnlAoGBAPHVvTfSNTmALWhoZ0DF7fkXC1S6qDVUQ5Pny8C8o7Jx1x+c4PtP\n\
RAbaQOIP5L1ukfZnKSC0hw9NYUlnyju/tYizN3AzPmwnTY6H0vIrjCZThjZwJ7tn\n\
ve8triLp57c9PTW69Der9Z2jrktwIje8b9Ebi4bbeSefwHtrvxYtlk8bAoGBAM3n\n\
Kt4sRYFWWBZrOElDuVb7hXQu6rkdDaIT3iCEX9wFkJGB3PZ4R9x0hmIfabtuU0Nq\n\
PKdi3ln1nwuoMLbOUYKBH3/YoUuXj6ijbXGmQm0YeHtiFJRSV9mLJaWqXkJpNGvc\n\
26LM+daTLxRQqpXGUikKmSxmt7DutJQgVCUNayLHAoGBAJI1DO7gsbkP22QSKsqo\n\
X5WG7xzMtMF5LloPe8oMwlMyLEM6j3Kgm5og/bUusrYsUSbNe7oAKt9/gt/kVgoF\n\
f3UkFNJKyOSOZn9Tcp9i4JqTSMNEz2Cn+dbOoUcObz8DUSxY2SmHVzl1Kf0F0Eou\n\
LNQZeSORMRBZrv9vRtnbudIdAoGBALSjBDmrj0KblGX+pH+p+XR07qxx6JyD/4zc\n\
bzgJyetFuoHc8xQLi8e9NpPoySKU9FklX5bdpwI2+NQKNsp5kIq0awUG8OJXUcH5\n\
ti9JU+dP24srDbDd2JJSf7GqGE2c7E9gkBNwThLQRzJEXpNNTJES6jRI3QhNMoDt\n\
J8Tl08LLAoGBAMWSyVZ7nDBtMa7q2F1kSZyi6jSpaPWGyV5Eo1Rp41bEd18o+8cA\n\
zJYLqRzbwsPWUBDYwJcs+BDWkUuLw52LVD2Mb3VmtFgB3VsCDV87WAFCmiM+7zzM\n\
2iJa0vwVMCo5/2pa+DflukS4V4mEfX4fikvKJuB4c/dKaGa26aV5/P9h\n\
-----END RSA PRIVATE KEY-----\n";
    mkdir("./certs", 0755);
    InitTls(mqtt_ca_file_.c_str(), mqtt_ca);
    InitTls(mqtt_cert_file_.c_str(), mqtt_cert);
    InitTls(mqtt_key_file_.c_str(), mqtt_key);

    mqtt_servcie_topic_ = "$aws/things/" + sn_ + "/shadow/name/service/update";
    mqtt_property_topic_ = "$aws/things/" + sn_ + "/shadow/name/property/update";
    LOGI("sn:%s\n", mqtt_servcie_topic_.c_str());
    /* Load OpenSSL */
    SSL_load_error_strings();
    ERR_load_BIO_strings();
    OpenSSL_add_all_algorithms();
    SSL_library_init();

    mqtt_send_buf_ = new uint8_t[MQTT_BUF_SIZE];
    mqtt_recv_buf_ = new uint8_t[MQTT_BUF_SIZE];
    mqtt_client_.publish_response_callback_state = this;
    
}

AwsIot::~AwsIot() {
    if (mqtt_sockfd_ != NULL) BIO_free_all((BIO *)mqtt_sockfd_);
    if (mqtt_send_buf_ != NULL) delete[] mqtt_send_buf_;
    if (mqtt_recv_buf_ != NULL) delete[] mqtt_recv_buf_;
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
        if(client->socketfd!=NULL)
        BIO_free_all(client->socketfd);
    }
    if (client->error != MQTT_ERROR_INITIAL_RECONNECT)
        LOGE("MqttReconnect: called while client was in error state \"%s\"\n", mqtt_error_str(client->error));
    LOGI("COME HERE\n");
    SSL_CTX *ssl_ctx;
    BIO *sockfd;
    open_nb_socket(&sockfd, &ssl_ctx, iot->mqtt_host_.c_str(), iot->mqtt_port_.c_str(),
                   iot->mqtt_ca_file_.c_str(), iot->mqtt_cert_file_.c_str(), iot->mqtt_key_file_.c_str());
    LOGI("COME HERE\n");
    if (sockfd == NULL) {
        //LOGE("Failed to open ssl socket");
        return;
    }
    LOGI("COME HERE\n");
    iot->mqtt_sockfd_ = sockfd;
    LOGI("COME HERE\n");
    mqtt_reinit(client, (mqtt_pal_socket_handle)iot->mqtt_sockfd_,
                iot->mqtt_send_buf_, MQTT_BUF_SIZE,
                iot->mqtt_recv_buf_, MQTT_BUF_SIZE);
    LOGI("COME HERE\n");
    const char *client_id = NULL;
    uint8_t connect_flags = MQTT_CONNECT_CLEAN_SESSION;
    const char *lwt_topic = "mgv/things/c202306080000001/shadow/name/property/update";
    const char *lwt_msg = "{\"online\":0}";
    if (MQTT_OK == mqtt_connect(client, client_id, lwt_topic, lwt_msg, strlen(lwt_msg), NULL, NULL, connect_flags, 400))
        iot->mqtt_connected_ = true;
    mqtt_subscribe(client, iot->mqtt_servcie_topic_.c_str(), 0);
}

void AwsIot::PublishResponse(void **client_iot, mqtt_response_publish *published) {
    //AwsIot *iot = *((AwsIot **)client_iot);
    LOGD("MQTT Rx: %s\n", published->application_message);
    if (published->application_message && BASECOMPONENT->new_ctrl_msg_callback_) { // need callback and has message
        int32_t ret = BASECOMPONENT->ParseCmd((const char *)published->application_message);
        if(ret==0){
            BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
            //send response
            // cJSON *state = cJSON_GetObjectItem(iot->response_json_, "state");
            // cJSON *reported = cJSON_GetObjectItem(state, "reported");
            // cJSON *res_cmd_node = cJSON_GetObjectItem(reported, "cmd");
            // cJSON *res_state_node = cJSON_GetObjectItem(reported, "state");
            // cJSON_SetValuestring(res_cmd_node, iot->cmd_);
            // cJSON_SetNumberValue(res_state_node, status);
            // if (cJSON_PrintPreallocated(iot->response_json_, (char *)iot->cmd_data_buffer_, CMD_DATA_BUF_SIZE, 0)) {
            //     mqtt_publish(&iot->mqtt_client_, iot->mqtt_property_topic_.c_str(), iot->cmd_data_buffer_, strlen(iot->cmd_data_buffer_), 0);
            // }
        }
    }
}

bool AwsIot::IsConnected() {
    return mqtt_connected_;
}

// int32_t AwsIot::PostJson(void) {
//     char *part_json_str = BASECOMPONENT->PropertyToJson();
//     if (part_json_str == NULL) return -1;
//     MQTTErrors ret = mqtt_publish(&mqtt_client_, mqtt_property_topic_.c_str(), part_json_str, strlen(part_json_str), 0);
//     if (ret != MQTT_OK) return -3;
//     return 0;
// }
int32_t AwsIot::PostJson(const char *key_path) {
    char *part_json_str = NULL;
    
    if (key_path==NULL){
        part_json_str = BASECOMPONENT->PropertyToJson();
    }else{
        part_json_str = BASECOMPONENT->PropertyToJson(key_path);
    }if (part_json_str == NULL) return -1;

    int32_t len = strlen(part_json_str);
    if (this->IsConnected()) {
        MQTTErrors ret = mqtt_publish(&mqtt_client_, mqtt_property_topic_.c_str(), part_json_str, len, 0);
        if (ret != MQTT_OK) return -3;
        LOGI("mqtt_send:post_str:%s", part_json_str);
    }
    if (BLE_CLIENT->IsConnected() && len < 512){
        BLE_CLIENT->SendData((const uint8_t *)part_json_str, strlen(part_json_str));
        LOGI("ble_send:post_str:%s", part_json_str);
    }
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
    http_request_.ResetHeaders();
    http_request_.AddHeader("Content-Type:application/json");
    std::string bind_url = url_prefix_ + "/api/dev/device/bind";
    this->PostFile(bind_url.c_str(), (uint8_t *)strJsonData.c_str(), strJsonData.size(), &response);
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
int32_t AwsIot::DownloadFile(const char* remote_url,const char* dest_path){
    int32_t ret = http_request_.DownloadFile((const char *)remote_url, dest_path, [&](curl_off_t total, curl_off_t now) -> void {
        if (total == 0) {
            return ;
        }
        int mDownloadProgress = 0;
        int progress = (now * 100) / total;
        progress = progress >= 100 ? 99 : progress;
        if (progress % 2 == 0 && progress != mDownloadProgress) {
            LOGD("HTTP curl download ota firmware progress [%d]/[%d], progress = %d%%", (int)now, (int)total, progress);
        }
        mDownloadProgress = progress;
    });
    if(ret ==0)
        return DOWNLOAD_SUCCESS;
    else
        return HTTP_ERR;
}
//调用后台的接口获取链接预签名
int32_t AwsIot::PresignUrl(const char *filename, const char *category, const char *sub_category, uint32_t method) {
    std::string presign_url = url_prefix_ + "/api/dev/device/v2/presigned_url";
    http_request_.AddHeader("Content-Type:application/json"); //服务器后台要求为这一个格式
    HttpResponse response;
    if (method == 1) // POST
    {
        Json::Value query_param;
        query_param["filename"] = filename;
        query_param["sn"] = sn_;
        query_param["category"] = category;
        query_param["sub_category"] = sub_category;
        LOGI("query_param:%s\n", query_param.toStyledString().c_str());
        PostFile(presign_url.c_str(), (uint8_t *)query_param.toStyledString().c_str(), query_param.toStyledString().size(), &response);
        LOGI("body:%s\n", response.body.c_str());
        for (const auto &header : response.headers) {
            LOGI("header:%s", header.c_str());
        }
        cJSON *rec_json = cJSON_Parse((const char *)response.body.c_str());
        if (rec_json != NULL) {
            if (cJSON_GetObjectItem(rec_json, "code")->valueint!=0){
                return HTTP_ERR;
            }
            cJSON *cjson_data = cJSON_GetObjectItem(rec_json, "data");
            if (cjson_data != NULL) {
                s3_param.url = cJSON_GetObjectItem(cjson_data, "url")->valuestring;
                cJSON *cjson_fileds = cJSON_GetObjectItem(cjson_data, "fields");
                if (cjson_fileds != NULL) {
                    s3_param.key = std::string(cJSON_GetObjectItem(cjson_fileds, "key")->valuestring);
                    s3_param.policy = std::string(cJSON_GetObjectItem(cjson_fileds, "policy")->valuestring);
                    s3_param.x_amz_algorithm = std::string(cJSON_GetObjectItem(cjson_fileds, "x-amz-algorithm")->valuestring);
                    s3_param.x_amz_credential = std::string(cJSON_GetObjectItem(cjson_fileds, "x-amz-credential")->valuestring);
                    s3_param.x_amz_date = std::string(cJSON_GetObjectItem(cjson_fileds, "x-amz-date")->valuestring);
                    s3_param.x_amz_signature = std::string(cJSON_GetObjectItem(cjson_fileds, "x-amz-signature")->valuestring);
                    s3_param.filename = filename;
                    cJSON_Delete(rec_json);
                    return POST_SUCCESS;
                }
            }
        }
        return HTTP_ERR;
    } else if (method == 2) { // GET
        presign_url = presign_url + "?filename=" + filename + "&sn=" + sn_ + "&category=" + category + "&sub_category=" + sub_category;
        LOGI("presign_url:%s", presign_url.c_str());
        GetFile(presign_url.c_str(), &response);
        printf("%s", response.body.c_str());
        cJSON *rec_json = cJSON_Parse((const char *)response.body.c_str());
        if (rec_json != NULL) {
            cJSON *cjson_data = cJSON_GetObjectItem(rec_json, "data");
            if (cjson_data != NULL) {

                s3_param.data = (const char *)cjson_data->valuestring;
            }
            cJSON_Delete(rec_json);
            return DOWNLOAD_SUCCESS;
        }
    }
    return HTTP_ERR;
}

std::string AwsIot::CombinedData(const uint8_t *data, uint32_t data_len) {
    std::string strJsonData;
    http_request_.ResetHeaders();
    http_request_.AddHeader("User-Agent:");
    http_request_.AddHeader("Accept:*/*");
    // http_request_.AddHeader("Host:mower-ay.s3.amazonaws.com");
    http_request_.AddHeader("Accept-Encoding:gzip,deflate,br");
    http_request_.AddHeader("Connection:keep-alive");
    http_request_.AddHeader("Content-Type:multipart/form-data; boundary=--------------------------138561244027065208543259");
    std::ostringstream oss_t;
    oss_t << "----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
             "name=\"x-amz-signature\"\r\n\r\n"
          << s3_param.x_amz_signature
          << "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
             "name=\"x-amz-date\"\r\n\r\n"
          << s3_param.x_amz_date
          << "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
             "name=\"x-amz-credential\"\r\n\r\n"
          << s3_param.x_amz_credential
          << "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
             "name=\"x-amz-algorithm\"\r\n\r\n"
          << s3_param.x_amz_algorithm
          << "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
             "name=\"policy\"\r\n\r\n"
          << s3_param.policy
          << "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
             "name=\"key\"\r\n\r\n"
          << s3_param.key
          << "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
             "name=\"file\"; filename=\""
          << s3_param.filename << "\""
          << "\r\nContent-Type: octet-stream\r\n\r\n";
    oss_t.write(reinterpret_cast<char *>((char *)data), data_len);

    oss_t << "\r\n----------------------------138561244027065208543259--\r\n";
    strJsonData = oss_t.str();
    printf("%s\n,strlen:%ld", strJsonData.c_str(), strJsonData.size());
    
    return strJsonData;
}

int32_t AwsIot::HandleFile(const char *filename, const char *category, int32_t method, const uint8_t *data, uint32_t data_len, const char *dest_path) {
    std::string parent_category;
    if(strcmp(category,"map")==0||strcmp(category,"path")==0)
        parent_category = "device";
    else if(strcmp(category,"picture")==0||strcmp(category,"log")==0)
        parent_category = "log";
    else if(strcmp(category,"firmware")==0)
        parent_category = "firmware";

    http_request_.ResetCurl();//频繁调用curl和切换方法，在这之前清除一下之前的配置的头部信息
    int32_t ret = PresignUrl(filename, parent_category.c_str(), category, method); //请求后台获取预链接（下载或者上传的）
    if(ret == HTTP_ERR){
        LOGE("data_err!!\n");
        return ret;
    }
        
    http_request_.ResetCurl(); // 频繁调用curl和切换方法，在这之前清除一下之前的配置的头部信息
    if (method == METHOD_POST) {
        std::string strJsonData;
        strJsonData = CombinedData(data, data_len);
        HttpResponse response;
        ret = PostFile(s3_param.url.c_str(), (uint8_t *)strJsonData.c_str(), strJsonData.size(), &response);
        if(ret == 0){
        LOGI("send_success\n");
            return POST_SUCCESS;
        }else{
            LOGI("send_err\n");
            return HTTP_ERR;
        }
        
    } else if (method == METHOD_GET) {
        LOGI("url:%s,dest_path:%s",s3_param.data.c_str(), dest_path);
        ret = DownloadFile(s3_param.data.c_str(), dest_path);
        
    }
    // uint32_t post_offset = 0;
    // char *global_post_buf = NULL;
    // global_post_buf = (char *)malloc(4096);
    // memset(global_post_buf, 0, 4096);

    // memcpy(global_post_buf + post_offset,
    //        "----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
    //        "name=\"AWSAccessKeyId\"\r\n\r\n",
    //        111);
    // post_offset = strlen(global_post_buf);

    // memcpy(global_post_buf + post_offset, key_id.c_str(), key_id.size());
    // post_offset = strlen(global_post_buf);

    // memcpy(global_post_buf + post_offset,
    //        "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
    //        "name=\"key\"\r\n\r\n",
    //        102);
    // post_offset = strlen(global_post_buf);

    // memcpy(global_post_buf + post_offset, key.c_str(), key.size());
    // post_offset = strlen(global_post_buf);

    // memcpy(global_post_buf + post_offset,
    //        "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
    //        "name=\"policy\"\r\n\r\n",
    //        105);
    // post_offset = strlen(global_post_buf);

    // memcpy(global_post_buf + post_offset, policy.c_str(), policy.size());
    // post_offset = strlen(global_post_buf);

    // memcpy(global_post_buf + post_offset,
    //        "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
    //        "name=\"signature\"\r\n\r\n",
    //        108);
    // post_offset = strlen(global_post_buf);
    // memcpy(global_post_buf + post_offset, signature.c_str(), signature.size());
    // post_offset = strlen(global_post_buf);

    // memcpy(global_post_buf + post_offset,
    //        "\r\n----------------------------138561244027065208543259\r\nContent-Disposition: form-data; "
    //        "name=\"file\"; filename=\"",
    //        111);
    // post_offset = strlen(global_post_buf);
    // memcpy(global_post_buf + post_offset, "qyh_test_path.json", 18);
    // post_offset = strlen(global_post_buf);

    // memcpy(global_post_buf + post_offset, "\"\r\nContent-Type: application/octet-stream\r\n\r\n", 45);
    // post_offset = strlen(global_post_buf);
    // memcpy(global_post_buf + post_offset, data_test, sizeof(data_test));
    // post_offset += sizeof(data_test);
    // memcpy(global_post_buf + post_offset, "\r\n----------------------------138561244027065208543259--\r\n", 58);
    // post_offset += 58;
    // LOGI("buf_len:%ld,post_offset:%d\n", strlen(global_post_buf), post_offset);
    // printf("str:\n%s\n", global_post_buf);
    // this->PostFile("https://mower-eu.s3.amazonaws.com/", (uint8_t *)global_post_buf, post_offset, NULL);
    // LOGI("body:%s\n", response.body.c_str());
    // for (const auto &header : response.headers) {
    //     LOGI("header:%s", header.c_str());
    // }
    return 0;
}