
#include "http_client.h"
#include <file_utils.h>
#include <ld_log.h>
#include <string.h>

#define HTTP_TYPE_GET 0
#define HTTP_TYPE_POST 1
#define HTTP_TYPE_FILE 2

HttpRequest::HttpRequest() {
    // static bool is_init = false;
    // if (!is_init) curl_global_init(CURL_GLOBAL_DEFAULT);
    curl_global_init(CURL_GLOBAL_ALL);
    curl_ = curl_easy_init();
    if (!curl_) LOGE("curl_easy_init() failed\n");

    timeout_ms_ = 3000;
    header_chunk_ = NULL;
    header_count_ = 0;
}

HttpRequest::~HttpRequest() {
    curl_easy_cleanup(curl_);
    if (header_chunk_) curl_slist_free_all(header_chunk_);
}

int32_t HttpRequest::SetSslCa(const char *ca_path) {

    if ((ca_path == NULL) || (!FileUtils::FileExist(ca_path))) {
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYHOST, 0L);
        LOGW("SSL CA file not exist, ignore ssl verify\n");
    } else {
        curl_easy_setopt(curl_, CURLOPT_SSLCERTTYPE, "PEM");
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(curl_, CURLOPT_CAINFO, ca_path);
    }
    return 0;
}

int32_t HttpRequest::AddHeader(const char *header) {
    header_chunk_ = curl_slist_append(header_chunk_, header);
    if (header_chunk_ == NULL) {
        LOGE("curl_slist_append() failed\n");
        return 0;
    }
    header_count_++;
    return header_count_;
}

void HttpRequest::ResetHeaders() {
    if (header_chunk_) curl_slist_free_all(header_chunk_);
    header_chunk_ = NULL;
    header_count_ = 0;
}

void HttpRequest::SetTimeout(int32_t timeout_ms) {
    timeout_ms_ = timeout_ms;
}

int32_t HttpRequest::Get(const char *url, HttpResponse *response) {
    // AddHeader("Content-Type: text/html");
    // PrepareRequest(url, response, HTTP_TYPE_GET);

    std::string strJsonData;
    strJsonData = "{\"sn\":\"c202306080000001\",\"user_id\":33}";
    AddHeader("Content-Type:application/json");
    curl_easy_setopt(curl_, CURLOPT_POST, 1);
    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_chunk_);
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDS, strJsonData.c_str());
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDSIZE, strJsonData.size());
    curl_easy_setopt(curl_, CURLOPT_URL, "http://192.168.160.69:19880/api/dev/device/bind");

    curl_easy_setopt(curl_, CURLOPT_VERBOSE, 1); // 打印出具体http协议字段

    CURLcode res = curl_easy_perform(curl_);
    int HTTP_flag = 0;
    curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &HTTP_flag);
    if (res != CURLE_OK) LOGE("curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
    LOGI("get success,http_flag:%d\n", HTTP_flag);
    if (response) curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response->status_code);
    return res;
}

int32_t HttpRequest::Post(const char *url, const char *str, HttpResponse *response) {

    PrepareRequest(url, response, HTTP_TYPE_POST);

    curl_easy_setopt(curl_, CURLOPT_POSTFIELDSIZE, strlen(str));
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDS, str);

    CURLcode res = curl_easy_perform(curl_);
    if (res != CURLE_OK) LOGE("curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
    if (response) curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response->status_code);

    return res;
}

int32_t HttpRequest::Post(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response) {
    AddHeader("Content-Type:application/json");
    PrepareRequest(url, response, HTTP_TYPE_POST);

    curl_easy_setopt(curl_, CURLOPT_POSTFIELDSIZE, data_size);
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDS, data);

    CURLcode res = curl_easy_perform(curl_);
    if (res != CURLE_OK) LOGE("curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
    if (response) curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response->status_code);

    return res;
}

int32_t HttpRequest::Upload(const char *url, const char *file_path, const char *file_type, HttpResponse *response) {

    PrepareRequest(url, response, HTTP_TYPE_FILE);

    curl_mime *mime;
    curl_mimepart *part;
    mime = curl_mime_init(curl_);
    part = curl_mime_addpart(mime);
    curl_mime_name(part, "file_upload");
    curl_mime_filedata(part, file_path);
    curl_mime_filename(part, FileUtils::GetFileNameFromPath(file_path));
    if (file_type) curl_mime_type(part, file_type);

    curl_easy_setopt(curl_, CURLOPT_MIMEPOST, mime);

    CURLcode res = curl_easy_perform(curl_);
    if (res != CURLE_OK) LOGE("curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
    if (response) curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response->status_code);
    curl_mime_free(mime);

    return res;
}

int32_t HttpRequest::Upload(const char *url, const uint8_t *data, int32_t data_size, const char *file_name, const char *file_type, HttpResponse *response) {

    PrepareRequest(url, response, HTTP_TYPE_FILE);

    curl_mime *mime;
    curl_mimepart *part;
    mime = curl_mime_init(curl_);
    part = curl_mime_addpart(mime);
    curl_mime_name(part, "file_upload");
    curl_mime_data(part, (const char *)data, data_size);
    curl_mime_filename(part, file_name);
    if (file_type) curl_mime_type(part, file_type);

    curl_easy_setopt(curl_, CURLOPT_MIMEPOST, mime);

    CURLcode res = curl_easy_perform(curl_);
    if (res != CURLE_OK) LOGE("curl_easy_perform() failed: %s,%d\n", curl_easy_strerror(res), res);
    LOGE("post success\n");
    if (response) curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response->status_code);
    curl_mime_free(mime);
    return res;
}

void HttpRequest::PrepareRequest(const char *url, HttpResponse *response, int32_t type) {
    const int32_t type_values[][3] = {
        {1L, 0L, 0L}, // GET
        {0L, 1L, 0L}, // POST
        {0L, 0L, 0L}, // FILE
    };
    
    curl_easy_setopt(curl_, CURLOPT_URL, url);
    curl_easy_setopt(curl_, CURLOPT_TIMEOUT_MS, timeout_ms_);
    curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT_MS, timeout_ms_);
    curl_easy_setopt(curl_, CURLOPT_FOLLOWLOCATION, 1L);

    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_chunk_);
    curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);

    curl_easy_setopt(curl_, CURLOPT_HTTPGET, type_values[type][0]);
    curl_easy_setopt(curl_, CURLOPT_POST, type_values[type][1]);
    curl_easy_setopt(curl_, CURLOPT_MIMEPOST, type_values[type][2]);
    curl_easy_setopt(curl_, CURLOPT_VERBOSE, 1); // 打印出具体http协议字段
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDSIZE, 0L);
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDS, NULL);

    if (response) {
        LOGE("Have response");
        curl_easy_setopt(curl_, CURLOPT_HEADERFUNCTION, ResponseHeaderCallback);
        curl_easy_setopt(curl_, CURLOPT_HEADERDATA, response);
        curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, ResponseWriteCallback);
        curl_easy_setopt(curl_, CURLOPT_WRITEDATA, response);
        response->Reset();
    } else {
        LOGE("dont Have response");
        // curl_easy_setopt(curl_, CURLOPT_HEADERFUNCTION, NULL);
        // curl_easy_setopt(curl_, CURLOPT_HEADERDATA, NULL);
        // curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, NULL);
        // curl_easy_setopt(curl_, CURLOPT_WRITEDATA, NULL);
    }
}

size_t HttpRequest::ResponseWriteCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    HttpResponse *response = (HttpResponse *)userp;
    response->body.append((char *)contents, size * nmemb);
    LOGE("body:%s", response->body.c_str());
    return size * nmemb;
}

size_t HttpRequest::ResponseHeaderCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    HttpResponse *response = (HttpResponse *)userp;
    response->headers.push_back((char *)contents);
    LOGE("header:%s", (char*)contents);
    return size * nmemb;
}
