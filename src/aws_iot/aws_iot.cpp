
#include "aws_iot.h"
#include "aws_sigv4.h"
#include "base_component.h"
#include "event_bus.h"
#include "event_def.h"
#include "file_utils.h"
#include "http_client.h"
#include "jsoncpp/json/json.h"
#include "ld_log.h"
#include "md5.h"
#include "openssl_socket.h"
#include "shm_cfg.h"
#include <fstream>
#include <sstream>
#include <unistd.h>
#include <iomanip>

#define MQTT_BUF_SIZE (40 * 1024)

void InitTls(const char *file_path, const char *key) {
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
    // 文件路径
    std::string file_path = "/oem/bin/sys_data/factory/machine_info.json";

    // 读取文件内容
    std::ifstream ifs(file_path);
    if (ifs.fail()) {
        LOGE("Failed to open file:\n ");
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string content = ss.str();
    ifs.close();
    // 解析JSON字符串
    Json::Value root;
    Json::Reader reader;
    bool parsingSuccessful = reader.parse(content, root);
    if (!parsingSuccessful) {
        LOGE("Failed to parse JSON:%s\n", reader.getFormattedErrorMessages());
    }

    // 提取sn字段的值
    if (root.isMember("sn") && root["sn"].isString()) {
        sn_ = root["sn"].asString();
        LOGI("Serial Number (SN):%s\n", sn_.c_str());
    } else {
        LOGE("Failed to find 'sn' field in the JSON or it's not a string.\n");
       
    }
    if (root.isMember("aws_iot_host") && root["aws_iot_host"].isString()) {
        mqtt_host_ = root["aws_iot_host"].asString();
        LOGI("aws_iot_host:%s\n", mqtt_host_.c_str());
    } else {
        LOGE("Failed to find 'aws_iot_host' field in the JSON or it's not a string.\n");
    }
    if (root.isMember("aws_iot_port") && root["aws_iot_port"].isString()) {
        mqtt_port_ = root["aws_iot_port"].asString();
        LOGI("aws_iot_port:%s\n", mqtt_port_.c_str());
    } else {
        LOGE("Failed to find 'aws_iot_port' field in the JSON or it's not a string.\n");
    }
    mqtt_ca_file_ = FileUtils::GetCurAppPath() +"certs/aws_mqtt.ca";
    mqtt_cert_file_ = FileUtils::GetCurAppPath() + "certs/aws_mqtt.cert";
    mqtt_key_file_ = FileUtils::GetCurAppPath() + "aws_iot_key_file";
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

    mqtt_servcie_topic_ = "$aws/things/" + sn_ + "/shadow/name/service/update";     // 服务器下发
    mqtt_property_topic_ = "$aws/things/" + sn_ + "/shadow/name/property/update";   // 客户端上报
    LOGI("sn:%s\n", mqtt_servcie_topic_.c_str());
    /* Load OpenSSL */
    SSL_load_error_strings();
    ERR_load_BIO_strings();
    OpenSSL_add_all_algorithms();
    SSL_library_init();

    mqtt_send_buf_ = new uint8_t[MQTT_BUF_SIZE];
    mqtt_recv_buf_ = new uint8_t[MQTT_BUF_SIZE];
    mqtt_client_.publish_response_callback_state = this;
    int res = 0;
    res = sem_init(&sem, 0, 0);
    if (res) {
        LOGE("Semaphore initialization failed!!\n");
    }
}

AwsIot::~AwsIot() {
    if (mqtt_sockfd_ != NULL) BIO_free_all((BIO *)mqtt_sockfd_);
    if (mqtt_send_buf_ != NULL) delete[] mqtt_send_buf_;
    if (mqtt_recv_buf_ != NULL) delete[] mqtt_recv_buf_;
    mAwsIotResponseThreadRunning = false;
    if (mAwsIotResponseThread.joinable())
        mAwsIotResponseThread.join();
}
void AwsIot::Init() {
}
void AwsIot::Start() {
    mqtt_init_reconnect(&mqtt_client_, MqttReconnect, this, PublishResponse);   // 注册回调函数
}
void AwsIot::Stop() {}

SSL_CTX *ssl_ctx=NULL;

/**
 * @brief 亚马逊连接断开重新连接回调函数
 * 打开回复线程PublishResponse
 * @param client 
 * @param reconnect_state_vptr 
 */
void AwsIot::MqttReconnect(mqtt_client *client, void **reconnect_state_vptr) {
    AwsIot *iot = *((AwsIot **)reconnect_state_vptr);
    iot->mqtt_connected_ = false;
    if (client->error != MQTT_ERROR_INITIAL_RECONNECT) {
        LOGW("MqttReconnect: reconnecting to %s:%s\n", iot->mqtt_host_.c_str(), iot->mqtt_port_.c_str());
        LOGE("MqttReconnect: called while client was in error state \"%s\"\n", mqtt_error_str(client->error));
        if (ssl_ctx != NULL){
            LOGD("free ssl ctx\n");
            SSL_CTX_free(ssl_ctx);
            ssl_ctx = NULL;
        }
            
        if (client->socketfd != NULL) {
            LOGD("free bio ctx\n");
            BIO_free_all(client->socketfd);
            client->socketfd = NULL;
        }
    }

    BIO *sockfd = NULL;
    open_nb_socket(&sockfd, &ssl_ctx, iot->mqtt_host_.c_str(), iot->mqtt_port_.c_str(),
                   iot->mqtt_ca_file_.c_str(), iot->mqtt_cert_file_.c_str(), iot->mqtt_key_file_.c_str());
    if (sockfd == NULL) {
        // LOGE("Failed to open ssl socket");
        return;
    }

    iot->mqtt_sockfd_ = sockfd;

    mqtt_reinit(client, (mqtt_pal_socket_handle)iot->mqtt_sockfd_,
                iot->mqtt_send_buf_, MQTT_BUF_SIZE,
                iot->mqtt_recv_buf_, MQTT_BUF_SIZE);

    const char *client_id = NULL;
    uint8_t connect_flags = MQTT_CONNECT_CLEAN_SESSION;
    std::string lwt_topic = "mgv/things/"+iot->sn_+"/shadow/name/property/update";
    LOGD("lwt_topic:%s\n", lwt_topic.c_str());
    const char *lwt_msg = "{\"online\":0}";
    if (MQTT_OK == mqtt_connect(client, client_id, lwt_topic.c_str(), lwt_msg, strlen(lwt_msg), NULL, NULL, connect_flags, 400))
        iot->mqtt_connected_ = true;
    mqtt_subscribe(client, iot->mqtt_servcie_topic_.c_str(), 0);
    if (iot->mAwsIotResponseThreadRunning==false){
        iot->mAwsIotResponseThreadRunning = true;
        iot->mAwsIotResponseThread = std::thread(AwsIot::ResponseJson, iot);
    }
}

/**
 * @brief 亚马逊消息响应回调函数
 * 根据"cmd"再次调用回调函数
 * @param client_iot 
 * @param published 
 */
void AwsIot::PublishResponse(void **client_iot, mqtt_response_publish *published) {
    AwsIot *iot = *((AwsIot **)client_iot);
    // LOGD("MQTT Rx: %s\n", published->application_message);
    if (published->application_message && BASECOMPONENT->new_ctrl_msg_callback_) { // need callback and has message
        int32_t ret = BASECOMPONENT->ParseCmd((const char *)published->application_message);
        if (ret == 0) {
            int32_t status = BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
            if (status == 1 && strcmp(BASECOMPONENT->cmd_,"ota_start")!=0) { //不知道为什么OTA升级每次都会发送一次信号量，排除掉这个
                // LOGI("status =1\n");
                cJSON *state = cJSON_GetObjectItem(BASECOMPONENT->response_json_, "state");
                cJSON *reported = cJSON_GetObjectItem(state, "reported");
                cJSON *res_cmd_node = cJSON_GetObjectItem(reported, "cmd");
                cJSON *res_state_node = cJSON_GetObjectItem(reported, "state");
                cJSON_SetValuestring(res_cmd_node, BASECOMPONENT->cmd_);
                cJSON_SetNumberValue(res_state_node, status);
                sem_post(&iot->sem);
                int sval;
                sem_getvalue(&iot->sem, &sval);
                // printf("post_sem:%d\n", sval);
            }

            // send response

            //  if (cJSON_PrintPreallocated(iot->response_json_, (char *)iot->cmd_data_buffer_, CMD_DATA_BUF_SIZE, 0)) {
            //      mqtt_publish(&iot->mqtt_client_, iot->mqtt_property_topic_.c_str(), iot->cmd_data_buffer_, strlen(iot->cmd_data_buffer_), 0);
            //  }
        }
        memset((char*)published->application_message, 0, strlen((const char *)published->application_message));
    }
}

void AwsIot::ResponseJson(void *param) {
    AwsIot *iot = (AwsIot *)param;
    while (iot->mAwsIotResponseThreadRunning) {
        // LOGI("waite sem\n");
        sem_wait(&iot->sem);
        int sval;
        sem_getvalue(&iot->sem, &sval);
        // printf("wait_sem:%d\n",sval);
        // LOGI("get sem\n");
        if (cJSON_PrintPreallocated(BASECOMPONENT->response_json_, (char *)BASECOMPONENT->cmd_data_buffer_, CMD_DATA_BUF_SIZE, 0)) {
            LOGI("response:%s,topic:%s", BASECOMPONENT->cmd_data_buffer_, iot->mqtt_servcie_topic_.c_str());
            mqtt_publish(&iot->mqtt_client_, iot->mqtt_servcie_topic_.c_str(), BASECOMPONENT->cmd_data_buffer_, strlen(BASECOMPONENT->cmd_data_buffer_), 0);
        }
    }
    sem_destroy(&iot->sem);
}
bool AwsIot::IsConnected() {
    return mqtt_connected_;
}
void AwsIot::SetConnected(bool status){
    mqtt_connected_ = status;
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

    if (key_path == NULL) {
        part_json_str = BASECOMPONENT->PropertyToJson();
    } else {
        part_json_str = BASECOMPONENT->PropertyToJson(2, key_path, "/state/reported/generation");
    }
    if (part_json_str == NULL) {
        LOGE("json err\n");
        return -1;
    }

    int32_t len = strlen(part_json_str);
    // 目前三种方式通讯：亚马逊iot、WiFi、蓝牙，有数据要发送的话，三种方式都判断一次，若连接均发送
    if (this->IsConnected()) {
        MQTTErrors ret = mqtt_publish(&mqtt_client_, mqtt_property_topic_.c_str(), part_json_str, len, 0);
        if (ret != MQTT_OK) return -3;
        LOGD("mqtt_send:post_str:%s,len:%d", part_json_str,len);
    }
    if (BLE_CLIENT->IsConnected() && len < 512) {
        BLE_CLIENT->SendData((char*)part_json_str, strlen(part_json_str));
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
int32_t AwsIot::GetFile(const char *url, HttpResponse *response) {
    http_request_.Get(url, response);
    return 0;
}

/**
 * @brief 预链接方式数据发送端口
 * @param url 
 * @param data 
 * @param data_size 
 * @param response 
 * @return int32_t 
 */
int32_t AwsIot::PostFile(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response) {
    return http_request_.Post(url, data, data_size, response);
}

/**
 * @brief sts方式数据发送端口
 * @param url 
 * @param data 
 * @param data_size 
 * @param response 
 * @return int32_t 
 */
int32_t AwsIot::PutFile(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response) {
    int32_t ret = -1;
    std::string first_part;
    std::string second_part;
    std::istringstream iss(url);

    // 读取第一个'/'之前的所有字符（在这种情况下应该是空的，因为没有字符）
    std::getline(iss, first_part, '/');

    // 读取第一个'/'之后的所有字符，直到流结束
    std::getline(iss, second_part, '\0'); // '\0' 表示字符串结束符，也可以省略

    // 如果路径以'/'开头，我们需要去掉第一个空字符串，并将剩余部分赋给first_part
    if (first_part.empty()) {
        // 去掉第一个'/'
        iss.ignore(1); // 忽略第一个'/'字符
        // 获取第一个'/'后的所有内容到first_part
        std::getline(iss, first_part, '/');

        // 获取剩余内容到second_part
        if (!iss.eof()) {
            std::getline(iss, second_part, '\0');
        }
    }

    // 现在first_part应该包含"device"，second_part应该包含"map/xxx.txt"
    LOGI("First part:%s, Second part:%s", first_part.c_str(), second_part.c_str());
    ret = AwsStsPut(first_part.c_str(), second_part.c_str(), (const uint8_t *)data, data_size, response);
    return ret;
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
int32_t AwsIot::DownloadFile(const char *remote_url, const char *dest_path, const char *category, const char *md5) {
    HttpRequest http_request;
    char dest_path_tmp[100];
    strcpy(dest_path_tmp, dest_path);
    strcat(dest_path_tmp, "_tmp");
    int32_t ret = http_request.DownloadFile((const char *)remote_url, dest_path_tmp, [&](curl_off_t total, curl_off_t now) -> void {
        if (total == 0) {
            return;
        }
        static uint32_t ota_start_time = 0;
        if (now == 0) {
            ota_start_time = NowMs();
        }
        static int download_progress = 0;
        static uint32_t ota_complete_time_estimate = 0;
        int progress = (now * 100) / total;
        progress = progress >= 100 ? 99 : progress;
        if (progress % 2 == 0 && progress != download_progress) {
            ota_complete_time_estimate = (uint32_t)(1.0 * (total - now) /
                                                    (now / (NowMs() - ota_start_time)));
            LOGD("download ota firmware progress [%d]/[%d], progress = %d%%, remain = %u", (int)now, (int)total, progress, ota_complete_time_estimate);
            if (strcmp(category, "firmware") == 0) {
                BASECOMPONENT->Set("/state/reported/ota_status/ota_state/", "downloading");
                BASECOMPONENT->Set("/state/reported/ota_status/ota_progress/", progress);
                BASECOMPONENT->Set("/state/reported/ota_status/ota_time_estimate/", (int32_t)ota_complete_time_estimate);
                BASECOMPONENT->Set("/state/reported/ota_status/ota_start_time/", (int32_t)ota_start_time);
                BASECOMPONENT->Set("/state/reported/ota_status/ota_data_len/", (int32_t)total);
                BASECOMPONENT->Set("/state/reported/mode/", "ota");
            }
        }
        download_progress = progress;
        // LOGI("publish ota start\n");
    });
    EventBus Evb;

    if (ret == 0) {
        MD5 md5_t;
        char *md5out = md5_t.digestFile((const char *)dest_path_tmp);
        LOGI("has downloaded file md5:%s", md5out);
        if (strcmp(md5out, md5) == 0) {
            std::ifstream aFile(std::string(dest_path_tmp), std::ios::binary);
            if (!aFile) {
                LOGE("can't open tmp::%s ", dest_path_tmp);
            }

            // 打开B文件以写入内容（这会覆盖B文件）
            std::ofstream bFile(std::string(dest_path), std::ios::binary | std::ios::trunc);
            if (!bFile) {
                LOGE("can't open true::%s ", dest_path);
                aFile.close(); // 关闭A文件
            }
            char buffer[4096]; // 缓冲区大小，可以根据需要调整
            while (aFile.read(buffer, sizeof(buffer))) {
                bFile.write(buffer, aFile.gcount()); // gcount()返回实际读取的字符数
            }
            if (aFile.gcount() > 0) {
                bFile.write(buffer, aFile.gcount());
            }

            // 关闭文件
            aFile.close();
            bFile.close();
            LOGI("copy %s to %s success\n", dest_path_tmp, dest_path);
            int result = std::remove(dest_path_tmp); // 使用c_str()获取C风格的字符串
            if (result != 0) {
                LOGE("tmp delete error\n");
            }
            LOGI("delete success:%s\n", dest_path_tmp);
                BASECOMPONENT->Set("/state/reported/ota_status/ota_state/", "success"); // 因为是非阻塞，所以要在这里赋值
                BASECOMPONENT->Set("/state/reported/ota_status/ota_progress/", 100);
                BASECOMPONENT->Set("/state/reported/ota_status/ota_time_estimate/", (int32_t)0);
            if (strcmp(category, "firmware") == 0) {
                // Json::Value update_mode_json;
                // update_mode_json["update_mode"] = "update_only";
                // LOGD("ota status:%s", update_mode_json.toStyledString().c_str());
                // Evb.SendEvent(EV_OTA_FIRMWARE_START, (const char *)update_mode_json.toStyledString().c_str(), update_mode_json.toStyledString().size());
                Evb.SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_SUCCESS);
            }
            return DOWNLOAD_SUCCESS;
        } else {
            BASECOMPONENT->Set("/state/reported/ota_status/ota_state/", "md5_error");
            LOGE("md5 verify failed\n");
            if (strcmp(category, "firmware") == 0) {
                Evb.SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL);
            }
        }
    } else {
        BASECOMPONENT->Set("/state/reported/ota_status/ota_state/", "failed");
        LOGI("Download Fail");
        if (strcmp(category, "firmware") == 0) {
            Evb.SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL);
        }
        return HTTP_ERR;
    }
    return HTTP_ERR;
}

/**
 * @brief 预链接获取
 * @param filename 文件名字
 * @param category 类别 device/record
 * @param sub_category 子类别 map/path
 * @param method 发送/接收
 * @return int32_t 
 */
int32_t AwsIot::PresignUrl(const char *filename, const char *category, const char *sub_category, uint32_t method) {
    std::string presign_url = url_prefix_ + "/api/dev/device/v2/presigned_url";
    http_request_.AddHeader("Content-Type:application/json"); // 服务器后台要求为这一个格式
    HttpResponse response;
    if (method == 1) {  // POST
        Json::Value query_param;
        std::string verification_token = gen_token(sn_);
        query_param["filename"] = filename;
        query_param["sn"] = sn_;
        query_param["category"] = category;
        query_param["sub_category"] = sub_category;
        query_param["verification_token"] = verification_token;
        LOGD("query_param:%s", query_param.toStyledString().c_str());
        PostFile(presign_url.c_str(), (uint8_t *)query_param.toStyledString().c_str(), query_param.toStyledString().size(), &response);
        LOGD("body:%s\n", response.body.c_str());
        for (const auto &header : response.headers) {
            LOGD("header:%s", header.c_str());
        }
        cJSON *rec_json = cJSON_Parse((const char *)response.body.c_str());
        if (rec_json != NULL) {
            if (cJSON_GetObjectItem(rec_json, "code")->valueint != 0) {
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

/**
 * @brief 文件处理函数
 * @param filename 文件名字
 * @param category 属性
 * @param method   1[发送],2[接收]
 * @param data
 * @param data_len 
 * @return int32_t 
 */
int32_t AwsIot::HandleFile(const char *filename, const char *category, int32_t method, const uint8_t *data, uint32_t data_len) {
    std::string parent_category;
    if (strcmp(category, "map") == 0 || strcmp(category, "path") == 0)
        parent_category = "device";
    else if (strcmp(category, "picture") == 0 || strcmp(category, "device") == 0)
        parent_category = "log";
    else if (strcmp(category, "record") == 0) {
        parent_category = "record";
    } else if (strcmp(category, "firmware") == 0 || strcmp(category, "voice_pack") == 0) {
        strcpy((char *)download_file_category.c_str(), category);
        strcpy((char *)download_file_md5.c_str(), (const char *)data);
        // LOGI("url:%s,dest_path:%s,dest_ptah:%p\n", filename, download_file_dest_path.c_str(), download_file_dest_path.c_str());
        if (strcmp(category, "firmware") == 0) {
            download_file_dest_path = OTA_FILE_DEST_PATH;
            parent_category = "firmware";
            std::thread download_thread(DownloadFile, filename, download_file_dest_path.c_str(), download_file_category.c_str(), download_file_md5.c_str());
            download_thread.detach();
        }
        if (strcmp(category, "voice_pack") == 0) {
            download_file_dest_path = VOICE_PACK_DEST_PATH;
            parent_category = "voice_pack";
            return DownloadFile(filename, download_file_dest_path.c_str(), download_file_category.c_str(), download_file_md5.c_str());
        }
        return 0;
    }

    http_request_.ResetCurl();                                                     // 频繁调用curl和切换方法，在这之前清除一下之前的配置的头部信息
    int32_t ret = PresignUrl(filename, parent_category.c_str(), category, method); // 请求后台获取预链接（下载或者上传的）
    if (ret == HTTP_ERR) {
        LOGE("data_err!!\n");
        return ret;
    }

    http_request_.ResetCurl(); // 频繁调用curl和切换方法，在这之前清除一下之前的配置的头部信息
    if (method == METHOD_POST) {
        std::string strJsonData;
        strJsonData = CombinedData(data, data_len);
        HttpResponse response;
        ret = PostFile(s3_param.url.c_str(), (uint8_t *)strJsonData.c_str(), strJsonData.size(), &response);
        if (ret == 0) {
            LOGI("send_success\n");
            return POST_SUCCESS;
        } else {
            LOGI("send_err\n");
            return HTTP_ERR;
        }

    } else if (method == METHOD_GET) {
        // LOGI("url:%s,dest_path:%s,dest_ptah:%p\n", s3_param.data.c_str(), ota_file_dest_path.c_str(), ota_file_dest_path.c_str());
        // std::thread download_thread(DownloadFile, s3_param.data.c_str(), ota_file_dest_path.c_str());
        // download_thread.detach();
    }
    return 0;
}

std::string get_md5(std::string &input) {
    MD5 md5_in;
    char *pp = const_cast<char*>(input.c_str());
    char *md5out = md5_in.digestString(pp);
    LOGI("md5out:%s", md5out);
    return md5out;
}
std::string AwsIot::gen_token(std::string &sn) {
    auto now = std::chrono::system_clock::now();
    auto now_time_t = std::chrono::system_clock::to_time_t(now);
    std::string time_stamp = std::to_string(now_time_t);
    std::string sn_time = sn + time_stamp;
    MD5 md5_in;
    char *pp = const_cast<char*>(sn_time.c_str());
    char *md5out = md5_in.digestString(pp);
    std::string token = md5out + time_stamp;
    LOGI("time_stamp:%s,sn_time:%s,token:%s",time_stamp.c_str(),sn_time.c_str(),token.c_str());
    return token;
}

/**
 * @brief sts发送链接获取
 * @return int32_t 
 */
int32_t AwsIot::PresignStsUrl(void) {
    LOGI("nowms:%ld", NowMs());
    if (s3_sts_total.expiration != 0) {
        if (NowMs() - s3_sts_total.expiration_time < (s3_sts_total.expiration - (uint64_t)1000) * 1000) {
            LOGI("no need to update sts nowms:%ld,expirtion_time:%ld", NowMs(), s3_sts_total.expiration_time);
            return 0;
        }
    }
    std::string presign_url = url_prefix_ + "/api/dev/device/v2/role/arn";
    http_request_.AddHeader("Content-Type:application/json"); // 服务器后台要求为这一个格式
    HttpResponse response;
    Json::Value query_param;
    std::string verification_token = gen_token(sn_);
    query_param["sn"] = sn_;
    query_param["verification_token"] = verification_token;
    LOGI("query_param:%s\n", query_param.toStyledString().c_str());
    PostFile(presign_url.c_str(), (uint8_t *)query_param.toStyledString().c_str(), query_param.toStyledString().size(), &response);
    printf("body:%s\n", response.body.c_str());
    for (const auto &header : response.headers) {
        LOGI("header:%s", header.c_str());
    }
    Json::Reader reader;
    Json::Value root;
    bool parsingSuccessful = reader.parse((const char *)response.body.c_str(), root);
    if (!parsingSuccessful) {
        // 解析失败，输出错误信息
        LOGE("Failed to parse JSON: ", reader.getFormattedErrorMessages());
        return -1;
    }
    if (root.isMember("data")) {
        s3_sts_total.expiration = root["data"]["duration_seconds"].asInt();
        s3_sts_total.endpoint = root["data"]["endpoint"].asString();
        s3_sts_total.region_id = root["data"]["region_id"].asString();
    }
   
    // 访问并输出解析后的数据
    if (root.isMember("data") && root["data"].isMember("device_arn")) {
        const Json::Value &deviceArn = root["data"]["device_arn"];
        s3_sts_total.device_sts_.access_key_id = deviceArn["access_key_id"].asString();
        // s3_sts_total.device_sts_.dir = deviceArn["dir"].asString();
        s3_sts_total.device_sts_.secret_access_key = deviceArn["secret_access_key"].asString();
        s3_sts_total.device_sts_.session_token = deviceArn["session_token"].asString();
        s3_sts_total.device_sts_.bucket_name = deviceArn["bucket_name"].asString();
        s3_sts_total.device_sts_.target_path["device"] = deviceArn["dir"]["device"].asString();
        s3_sts_total.device_sts_.target_path["record"] = deviceArn["dir"]["record"].asString();
        // printf("Device ARN Session Token:%s ", s3_sts_total.device_sts_.session_token.c_str());
        // LOGI("Device ARN Access Key:%s ", s3_sts_total.device_sts_.secret_access_key.c_str());
        // LOGI("Device ARN Key Id:%s ", s3_sts_total.device_sts_.access_key_id.c_str());
        // LOGI("Device ARN Record Directory: ", deviceArn["dir"]["record"].asString().c_str());
        //  ... 可以继续访问和输出其他字段
    } else {
        LOGE("data error");
        return -1;
    }

    if (root.isMember("data") && root["data"].isMember("log_arn")) {
        const Json::Value &logArn = root["data"]["log_arn"];
        s3_sts_total.log_sts_.access_key_id = logArn["access_key_id"].asString();
        // s3_sts_total.log_sts_.dir = logArn["dir"].asString();
        s3_sts_total.log_sts_.secret_access_key = logArn["secret_access_key"].asString();
        s3_sts_total.log_sts_.session_token = logArn["session_token"].asString();
        s3_sts_total.log_sts_.bucket_name = logArn["bucket_name"].asString();
        s3_sts_total.log_sts_.target_path["app_log"] = logArn["dir"]["app_log"].asString();
        s3_sts_total.log_sts_.target_path["bury_point"] = logArn["dir"]["bury_point"].asString();
        s3_sts_total.log_sts_.target_path["device_log"] = logArn["dir"]["device_log"].asString();
        s3_sts_total.log_sts_.target_path["picture"] = logArn["dir"]["picture"].asString();
    } else {
        LOGE("data error");
        return -1;
    }
    s3_sts_total.expiration_time = NowMs();
    return 0;
}
int getTime(char *timestr) {
    time_t timep = time(NULL);
    struct tm *utcTime = gmtime(&timep);
    sprintf(timestr, "%04d%02d%02dT%02d%02d%02dZ", utcTime->tm_year + 1900, utcTime->tm_mon + 1, utcTime->tm_mday,
            utcTime->tm_hour, utcTime->tm_min, utcTime->tm_sec);
    return 0;
}
static inline aws_sigv4_str_t construct_str(const char *cstr) {
    aws_sigv4_str_t ret = {.data = NULL, .len = 0};
    if (cstr) {
        ret.data = (unsigned char *)cstr;
        ret.len = strlen(cstr);
    }
    return ret;
}

int32_t AwsIot::AwsStsPut(const char *category, const char *dest_path, const uint8_t *data, uint32_t data_len,HttpResponse* response) {
    // 重置HTTP请求对象，清除之前配置的头部信息
    http_request_.ResetCurl(); // 频繁调用curl和切换方法，在这之前清除一下之前的配置的头部信息
    // 生成预签名的URL
    if (PresignStsUrl() != 0) {
        return -1;
    }
    // 根据category选择对应的STS凭证
    s3_sts_s *sts = NULL;
    if (strcmp(category, "device_log") == 0 || strcmp(category, "bury_point") == 0) {
        sts = &s3_sts_total.log_sts_;
    } else if (strcmp(category, "device") == 0 || strcmp(category, "path") == 0 || strcmp(category, "map") == 0 || strcmp(category, "record") == 0 || strcmp(category, "image") == 0)
        sts = &s3_sts_total.device_sts_;
    if (sts == NULL) {
        LOGE("sts not device_arn or log_arn");
        return -1;
    }

    char time[20];
    getTime(time);
    // 构造请求的URL 三元组
    // TODO:https://s3.us-east-1.amazonaws.com(url_request)  + / + MGV/device_log/AAAAAAAAAAAAAA301/(target_path) + 20240606_065857_log.txt(dest_path)
    std::string url_host    = sts->bucket_name;    // TODO 这里有问题，应该是s3 bucket url 
    std::string url_request = s3_sts_total.endpoint;
    std::string target_path = "/" + sts->target_path[category] + std::string(dest_path);
    std::string url         = url_request + target_path;
    LOGI("url_request:%s, target_path:%s", url_request.c_str(), target_path.c_str());
    LOGI("put url:%s", url.c_str());
    LOGI("secret_access_key:%s", sts->secret_access_key.c_str());
    LOGI("session_token:%s", sts->session_token.c_str());
    LOGI("access_key_id:%s", sts->access_key_id.c_str());
    LOGI("request date :%s", time);

    // 准备签名参数
    aws_sigv4_params_t sigv4_params = {
        .secret_access_key  = construct_str(sts->secret_access_key.c_str()),
        .access_key_id      = construct_str(sts->access_key_id.c_str()),
        .security_token     = construct_str(sts->session_token.c_str()),
        .method             = construct_str("PUT"),
        .uri                = construct_str(target_path.c_str()),
        .query_str          = construct_str(" "),
        .host               = construct_str(url_host.c_str()),
        .x_amz_date         = construct_str(time),
        .payload            = construct_str(NULL),
        .service            = construct_str("s3"),
        .region             = construct_str(s3_sts_total.region_id.c_str()),
    };

    // 生成签名
    aws_sigv4_header_t auth_header = {.name = construct_str(NULL), .value = construct_str(NULL)};
    int rc = aws_sigv4_sign(&sigv4_params, &auth_header);
    if (rc != 0)
        return -1;
    LOGI("sigv4        :%s\n", auth_header.value.data);
    LOGI("*************************\n");
    // canonical_headers->len =
    //         aws_sigv4_sprintf(canonical_headers->data, "host:%V\nx-amz-date:%V\nx-amz-security-token:%V\n",
    //                           &sigv4_params->host, &sigv4_params->x_amz_date, &sigv4_params->security_token);

    // 构造HTTP请求头
    std::string request_date = "x-amz-date: " + std::string(time);
    char request_Authorization[500] = "Authorization: ";
    strcat(request_Authorization, (const char *)auth_header.value.data);
    std::string request_host = "host: " + url_host;
    std::string request_token = "x-amz-security-token: " + sts->session_token;

    // 再次重置HTTP请求对象
    http_request_.ResetCurl(); // 频繁调用curl和切换方法，在这之前清除一下之前的配置的头部信息
    http_request_.AddHeader("x-amz-content-sha256: UNSIGNED-PAYLOAD");
    http_request_.AddHeader(request_host.c_str());
    http_request_.AddHeader(request_date.c_str());
    http_request_.AddHeader(request_Authorization);
    http_request_.AddHeader(request_token.c_str());

    // 发送PUT请求，将数据上传到S3
    int32_t status_code = http_request_.Put((char *)url.c_str(), data, data_len, response); // s3 restful api (PUT)
    LOGI("response code:%d\n", status_code);
    if ((status_code != CURLE_OK) && (status_code != 200)) {
        s3_sts_total.expiration = 0;
        return -1;
    } else {
        return 0;
    }
    return -1;
}
