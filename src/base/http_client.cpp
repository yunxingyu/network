
#include "http_client.h"
#include <file_utils.h>
#include <ld_log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#define HTTP_TYPE_GET 0
#define HTTP_TYPE_POST 1
#define HTTP_TYPE_FILE 2

HttpRequest::HttpRequest() {
    // static bool is_init = false;
    // if (!is_init) curl_global_init(CURL_GLOBAL_DEFAULT);
   // curl_global_init(CURL_GLOBAL_ALL);
    curl_ = curl_easy_init();
    if (!curl_) LOGE("curl_easy_init() failed\n");

    timeout_ms_ = 50000;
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

void HttpRequest::ResetCurl(){
    ResetHeaders();
    curl_easy_reset(curl_);
}

void HttpRequest::SetTimeout(int32_t timeout_ms) {
    timeout_ms_ = timeout_ms;
}

int32_t HttpRequest::Get(const char *url, HttpResponse *response) {
    PrepareRequest(url, response);
    curl_easy_setopt(curl_, CURLOPT_HTTPGET, 1);
    CURLcode res = curl_easy_perform(curl_);
    int HTTP_flag = 0;
    curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &HTTP_flag);
    if (res != CURLE_OK) LOGE("curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
    LOGI("get success,http_flag:%d\n", HTTP_flag);
    if (response) curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response->status_code);
    return res;
}

int32_t HttpRequest::Post(const char *url, const char *str, HttpResponse *response) {
    PrepareRequest(url, response);
    curl_easy_setopt(curl_, CURLOPT_POST, 1);
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDSIZE, strlen(str));
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDS, str);
    CURLcode res = curl_easy_perform(curl_);
    if (res != CURLE_OK) LOGE("curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
    if (response) curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response->status_code);

    return res;
}

/**
 * @brief 预链接发送端口
 * 
 * @param url 
 * @param data 
 * @param data_size 
 * @param response 
 * @return int32_t 
 */
int32_t HttpRequest::Post(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response) {
    PrepareRequest(url, response);
    curl_easy_setopt(curl_, CURLOPT_POST, 1);
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDSIZE, data_size);
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDS, data);

    CURLcode res = curl_easy_perform(curl_);
    if (res != CURLE_OK) LOGE("curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
    if (response) curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response->status_code);

    return res;
}

int32_t HttpRequest::Upload(const char *url, const char *file_path, const char *file_type, HttpResponse *response) {

    PrepareRequest(url, response);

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

    PrepareRequest(url, response);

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

void HttpRequest::PrepareRequest(const char *url, HttpResponse *response) {
    curl_easy_setopt(curl_, CURLOPT_URL, url);
    curl_easy_setopt(curl_, CURLOPT_TIMEOUT_MS, timeout_ms_);
    curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT_MS, timeout_ms_);
    curl_easy_setopt(curl_, CURLOPT_FOLLOWLOCATION, 1L);

    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_chunk_);
    curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);

    // curl_easy_setopt(curl_, CURLOPT_HTTPGET, type_values[type][0]);
    // curl_easy_setopt(curl_, CURLOPT_POST, type_values[type][1]);
    // curl_easy_setopt(curl_, CURLOPT_MIMEPOST, type_values[type][2]);
    curl_easy_setopt(curl_, CURLOPT_VERBOSE, 1); // 打印出具体http协议字段
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDSIZE, 0L);
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDS, NULL);

    if (response) {
        LOGI("Have response");
        curl_easy_setopt(curl_, CURLOPT_HEADERFUNCTION, ResponseHeaderCallback);
        curl_easy_setopt(curl_, CURLOPT_HEADERDATA, response);
        curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, ResponseWriteCallback);
        curl_easy_setopt(curl_, CURLOPT_WRITEDATA, response);
        response->Reset();
    } else {
        LOGI("dont Have response");
        // curl_easy_setopt(curl_, CURLOPT_HEADERFUNCTION, NULL);
        // curl_easy_setopt(curl_, CURLOPT_HEADERDATA, NULL);
        // curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, NULL);
        // curl_easy_setopt(curl_, CURLOPT_WRITEDATA, NULL);
    }
}

size_t HttpRequest::HttpCurlDownloadFile_write_data_cb(void *ptr, size_t size, size_t nmemb, FILE *stream) {
    size_t written;
    written = fwrite(ptr, size, nmemb, stream);
    return written;
}

int HttpRequest::HttpCurlDownloadFile_progress_func_cb(void *bar,
                                                          curl_off_t t, /* dltotal */
                                                          curl_off_t d, /* dlnow */
                                                          curl_off_t ultotal,
                                                          curl_off_t ulnow) {
    // LOGD(" ========== DownloadFile_progress ========= %d / %d \n", (int)d, (int)t);
    std::function<int(curl_off_t dl_total, curl_off_t dl_now)> *ptr = (std::function<int(curl_off_t dl_total, curl_off_t dl_now)> *)bar;
    (*ptr)(t, d);
    return 0;
}
int ensure_directory(const char *path) {
    char *dir = strdup(path);
    if (!dir) {
        perror("strdup");
        return -1;
    }
    char *last_slash = strrchr(dir, '/');
    if (last_slash) {
        *last_slash = '\0'; // 将路径分割为目录和文件名
    }

    struct stat st = {0};
    if (stat(dir, &st) == -1) {
        // 目录不存在，创建它
        if (mkdir(dir, 0755) == -1) {
            perror("Error creating directory");
            free(dir);
            return -1;
        }
    }
    free(dir);
    return 0;
}
// 阻塞式的下载文件
int32_t HttpRequest::DownloadFile(const char *url, const char *destFile, std::function<void(curl_off_t dl_total, curl_off_t dl_now)> cb) {
    std::string url_string = url;
    auto pos = url_string.find(":");
    std::string http_type = url_string.substr(0, pos);
    FLOGI("url:%s,http_type = %s,dest : %s\n",url,http_type.c_str(),destFile);
    FILE *fp;
    // 确保目录存在
    if (ensure_directory(destFile) == -1) {
        return -1;
    }

    fp = fopen(destFile, "wb");
    if (fp == nullptr) {
        FLOGD("Download open file err");
        return -1;
    }

    if (http_type == "https") {
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYHOST, 0L);
    }
    curl_easy_setopt(curl_, CURLOPT_HTTPGET, 1);
    curl_easy_setopt(curl_, CURLOPT_URL, url);
    curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, HttpCurlDownloadFile_write_data_cb);
    curl_easy_setopt(curl_, CURLOPT_WRITEDATA, fp);

    curl_easy_setopt(curl_, CURLOPT_NOPROGRESS, 0);
    curl_easy_setopt(curl_, CURLOPT_XFERINFOFUNCTION, HttpCurlDownloadFile_progress_func_cb);
    curl_easy_setopt(curl_, CURLOPT_XFERINFODATA, (void *)&cb);

    curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT, 20);
    curl_easy_setopt(curl_, CURLOPT_VERBOSE, 1L);
    curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1); // skip all signal handling(refer to https://curl.haxx.se/libcurl/c/CURLOPT_NOSIGNAL.html)
    curl_easy_setopt(curl_, CURLOPT_TIMEOUT, 2400);

    CURLcode res = curl_easy_perform(curl_);
    fclose(fp);
    if (res == CURLcode::CURLE_OK) {
        // LOGD(" ================ curl get http request done with success");
        long responseCode = 0;
        curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &responseCode);
        LOGD("got CURLINFO_RESPONSE_CODE : %d", (int)responseCode);
        if (responseCode >= 200 && responseCode < 300) {
            return 0;
        } else {
            LOGE("response code not 200 series, download failed");
            return -1;
        }
    } else {
        LOGE("curl curl_easy_perform failed:%d",res);
        FileUtils::RemoveFile(destFile);
        return -1;
    }
}

/**
 * @brief sts发送端口
 * 
 * @param url 
 * @param data 
 * @param data_size 
 * @param response 
 * @return int32_t 
 */
int32_t HttpRequest::Put(char *url,const uint8_t *data, int data_size, HttpResponse *response) {
    LOGI("start put");
    PrepareRequest(url, response);
    curl_easy_setopt(curl_, CURLOPT_UPLOAD, 1);
    curl_easy_setopt(curl_, CURLOPT_READFUNCTION, &ReadDataCallBack);
    curl_easy_setopt(curl_, CURLOPT_READDATA, (void *)data);
    curl_easy_setopt(curl_, CURLOPT_INFILESIZE_LARGE, (curl_off_t)data_size); // 上传的字节数
    LOGI("start curl_easy_perform");
    int32_t response_code = 0;
    CURLcode ret = curl_easy_perform(curl_); // 执行请求
    LOGI("ret:%d", ret);
    if (ret == 0) {
        curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response_code);
        return 0;
    } else {
        curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &response_code);
        return response_code;
    }
}
size_t HttpRequest::ReadDataCallBack(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t bytesToRead = size * nmemb;
    memcpy(contents, userp, strlen((char*)userp));
    return bytesToRead;
}
size_t HttpRequest::ResponseWriteCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    HttpResponse *response = (HttpResponse *)userp;
    response->body.append((char *)contents, size * nmemb);
    return size * nmemb;
}

size_t HttpRequest::ResponseHeaderCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    HttpResponse *response = (HttpResponse *)userp;
    response->headers.push_back((char *)contents);
    return size * nmemb;
}
