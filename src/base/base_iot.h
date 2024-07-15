
#pragma once

#include "http_client.h"
#include "inttypes.h"
#include "json_keypath.h"
#include <base_component.h>
class BaseIot {
public:
    BaseIot();
    virtual ~BaseIot();
    // void SetNewCtrlMsgCallback(int32_t (*callback)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len), void *user_arg = NULL);

    virtual int32_t PostJson(const char *key_path = NULL) = 0;
    //virtual int32_t PostJson(void) = 0;
    virtual int32_t UploadFile(HttpRequest *http_request, const char *file_path, const char *remote_url, const char *remote_file_name) = 0;
    virtual int32_t UploadFile(HttpRequest *http_request, const uint8_t *file_data, int32_t file_len, const char *remote_url, const char *remote_file_name) = 0;
    virtual int32_t HandleFile(const char *filename, const char *category, int32_t method, const uint8_t *data, uint32_t data_len) = 0;
    virtual int32_t GetFile(HttpRequest *http_request, const char *url, HttpResponse *response) = 0;
    // virtual int32_t PostFile(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response) = 0;
    virtual int32_t PutFile(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response) = 0;
    virtual int32_t BindServer(const char* sn, int32_t user_id) = 0;
    virtual bool IsConnected() = 0;
    virtual void SetConnected(bool status) = 0;
    virtual std::string GetSn() = 0;
    virtual void Init() = 0;
    virtual void Start() = 0;
    virtual void Stop() = 0;

protected:
    virtual int32_t PostFile(HttpRequest *http_request, const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response) = 0;

    // int32_t (*new_ctrl_msg_callback_)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len);
    // void *new_ctrl_msg_callback_user_arg_;
};
