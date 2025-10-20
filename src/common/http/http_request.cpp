
#include "http_request.h"
#include <file_utils.h>
#include <ld_log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define HTTP_TYPE_GET 0
#define HTTP_TYPE_POST 1
#define HTTP_TYPE_FILE 2

std::atomic<bool> HttpRequest::stop_flag_ {false};
std::atomic<bool> HttpRequest::post_status_ {false};
std::atomic<bool> HttpRequest::down_status_ {false};

HttpRequest::HttpRequest() {
    curl_ = curl_easy_init();
    if (!curl_) LOGE("curl_easy_init() failed\n");

    timeout_sec_ = 10 * 60;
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
    stop_flag_ = false;
}

void HttpRequest::ResetCurl(){
    ResetHeaders();
    curl_easy_reset(curl_);
}

void HttpRequest::SetTimeout(int32_t timeout_sec) {
    timeout_sec_ = timeout_sec;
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
 * @brief http请求端口
 * @param url 
 * @param data 
 * @param data_size 
 * @param response 
 * @return int32_t 
 */
int32_t HttpRequest::Post(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response, std::vector<std::string> header_lst,
        int32_t timeout_sec/* = 30*/,int32_t connect_timeout_sec/* = 20*/) {
    CURL *curl = nullptr;
    curl = curl_easy_init();

    if (curl == nullptr) {
        LOGE("curl init fail");
        return -1;
    }

    struct curl_slist* headers = nullptr;
    for (auto head_str : header_lst) {
        headers = curl_slist_append(headers, head_str.c_str());
    }
    
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeout_sec);            // 整体超时时间
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, connect_timeout_sec);     // 连接超时时间
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

    curl_easy_setopt(curl, CURLOPT_VERBOSE, 1); // 打印出具体http协议字段
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, ResponseHeaderCallback);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, response);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ResponseWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response);

    curl_easy_setopt(curl, CURLOPT_POST, 1);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, data_size);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, data);

    CURLcode res = curl_easy_perform(curl);
    long responseCode = 0;
    int ret = -1;
    if (res == CURLcode::CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &responseCode);
        LOGD("got CURLINFO_RESPONSE_CODE:%d", (int)responseCode);
        if (responseCode >= 200 && responseCode < 300) {
            LOGD("%s post success", url);
            ret = 0;
        } else {
            LOGE("%s responseCode not 200 series, CURLINFO_RESPONSE_CODE:%d", url, (int)responseCode);
        }
    } else {
        LOGW("curl post failed: %d[%s]", res, curl_easy_strerror(res));
        if (res == CURLE_OPERATION_TIMEDOUT) {
            LOGW("CURLE_OPERATION_TIMEDOUT");
            ret = 3;
        }
    }

    curl_easy_cleanup(curl);
    return ret;
}

int HttpRequest::UploadProgressCallBack(void *client, curl_off_t dl_total, curl_off_t dl_now, curl_off_t ul_total, curl_off_t ul_now) {
    auto http_client = static_cast<HttpRequest *>(client);

    // LOGW("ul_total:%d,ul_now:%d", ul_total, ul_now);

    if (http_client->stop_flag_) {
        LOGW("http_client->stop_flag_:%d", http_client->stop_flag_.load());
        return 1;
    }

    return 0;
}

int32_t HttpRequest::Post(const std::string& url, std::vector<std::string> header_lst, const std::string& file_path, std::map<std::string, std::string> request_form) {
    CURL *curl = nullptr;
    curl = curl_easy_init();
    if (curl == nullptr) {
        LOGE("curl init fail");
        return -1;
    }

    if (access(file_path.c_str(), F_OK | R_OK) != 0) {
        LOGE("file not exist or no read permission: %s", file_path.c_str());
        return -1;
    }
    FILE *file = fopen(file_path.c_str(), "rb");
    if (file == nullptr) {
        LOGE("failed to open file: %s", file_path.c_str());
        return -1;
    }

    post_status_ = true;
    stop_flag_ = false;

    struct curl_slist* headers = nullptr;
    for (auto head_str : header_lst) {
        headers = curl_slist_append(headers, head_str.c_str());
    }

    // 根据文件大小计算超时时间,20kB/s
    int size = FileUtils::GetFileSize(file_path);
    int timeout = size / 1024 / 20;
    LOGD("size:%d, timeout:%d", size, timeout);
    if (timeout <= 10) {
        timeout = 10;
    }
    timeout = timeout + 20;

    struct curl_httppost *post = nullptr;
    struct curl_httppost *last = nullptr;
    if (request_form.empty() == false) {
        for (auto &[k, v] : request_form) {
            curl_formadd(&post, 
                         &last, 
                         CURLFORM_COPYNAME, k.c_str(), 
                         CURLFORM_COPYCONTENTS, v.c_str(), 
                         CURLFORM_END);
        }
    }
    curl_formadd(&post, 
                 &last, 
                 CURLFORM_COPYNAME, "file", 
                 CURLFORM_FILE, file_path.c_str(), 
                 CURLFORM_END);

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPPOST, post);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeout);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);     // 启用进度回调
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &UploadProgressCallBack);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, this);

    CURLcode res = CURL_LAST;
    try {
        res = curl_easy_perform(curl);
    } catch (...) {
        fclose(file);
        post_status_ = false;
        LOGW("TODO:curl_easy_perform curl failed");
        return -1;
    }
    fclose(file);
    
    long responseCode = 0;
    int ret = -1;
    if (res == CURLcode::CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &responseCode);
        LOGD("got CURLINFO_RESPONSE_CODE:%d", (int)responseCode);
        if (responseCode >= 200 && responseCode < 300) {
            LOGD("%s post success, responseCode[%d]", url.c_str(), (int)responseCode);
            ret = 0;
        } else {
            LOGE("%s responseCode[%d] not 200 series", url.c_str(), (int)responseCode);
        }
    } else {
        LOGW("curl post failed: %d[%s]", res, curl_easy_strerror(res));
        if (res == CURLE_OPERATION_TIMEDOUT) {
            LOGW("CURLE_OPERATION_TIMEDOUT");
            ret = 3;
        }
    }

    curl_easy_cleanup(curl);

    post_status_ = false;
    return ret;
}

size_t HttpRequest::ReadCallback(void *ptr, size_t size, size_t nmemb, void *stream) {
    FILE *file = static_cast<FILE *>(stream);
    size_t retcode = fread(ptr, size, nmemb, file);
    LOGW("read[%d] data", retcode);
    return retcode;
}

size_t HttpRequest::WriteCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t real_size = size * nmemb;
    std::string *str = static_cast<std::string *>(userp);
    str->append(static_cast<char *>(contents), real_size);

    return real_size;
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
    curl_easy_setopt(curl_, CURLOPT_TIMEOUT, timeout_sec_);
    curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT, 60);    // 连接超时时间
    curl_easy_setopt(curl_, CURLOPT_FOLLOWLOCATION, 1L);

    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_chunk_);
    curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);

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
    }
}

size_t HttpRequest::HttpCurlDownloadFile_write_data_cb(void *ptr, size_t size, size_t nmemb, FILE *stream) {
    if (stop_flag_) {
        return -1;
    }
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
    auto http_client = static_cast<HttpRequest *>(bar);

    if (http_client->stop_flag_) {
        LOGW("http_client->stop_flag_:%d", http_client->stop_flag_.load());
        return 1;
    }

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

static curl_off_t get_downloaded_file_size(const char *filename) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        return 0; // 文件不存在或无法打开
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return 0; // fseek 失败
    }

    curl_off_t size = ftello(fp);
    fclose(fp);
    return size;
}

int32_t HttpRequest::DownloadFile(const char *url, const char *destFile, std::function<void(curl_off_t dl_total, curl_off_t dl_now)> cb) {
    std::string url_string = url;
    auto pos = url_string.find(":");
    std::string http_type = url_string.substr(0, pos);
    LOGI("timeout_sec[%d], url:%s, http_type:%s, dest:%s\n", timeout_sec_, url, http_type.c_str(), destFile);

    curl_off_t offset = get_downloaded_file_size(destFile);
    LOGD("offset:%d", (int)offset);

    FILE *fp;
    // 确保目录存在
    if (ensure_directory(destFile) == -1) {
        return -1;
    }

    fp = fopen(destFile, "ab");
    if (fp == nullptr) {
        FLOGD("Download open file err");
        return -1;
    }

    down_status_ = true;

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
    curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_LIMIT, 2);   // 60秒内每一秒传输数据都不超过1字节，则断开连接 经实测下载固件时切换网络60秒后报失败满足功能定义
    curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_TIME, 60);
    curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1); // 跳过所有信号处理
    curl_easy_setopt(curl_, CURLOPT_TIMEOUT, timeout_sec_); // 总体超时时间 [秒]

    curl_easy_setopt(curl_, CURLOPT_RESUME_FROM_LARGE, offset);     // 断点续传功能

    CURLcode res = curl_easy_perform(curl_);
    fclose(fp);

    int ret = -1;
    if (res == CURLcode::CURLE_OK) {
        long responseCode = 0;
        curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &responseCode);
        LOGD("got CURLINFO_RESPONSE_CODE: %d", (int)responseCode);
        if (responseCode >= 200 && responseCode < 300) {
            ret = 0;
        } else {
            ret = (int)responseCode;
            LOGE("response code not 200 series, download failed");
        }
    } else if (res == CURLE_ABORTED_BY_CALLBACK) {
        LOGE("Download aborted by callback, user stop stop_flag_[%d]", stop_flag_.load());
    } else {
        LOGE("curl curl_easy_perform failed:%d[%s]", res, curl_easy_strerror(res));
    }

    down_status_ = false;
    return ret;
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
    // LOGW("ResponseWriteCallback::%s, size:%d, nmemb:%d", (char *)contents, size, nmemb);
    return size * nmemb;
}

size_t HttpRequest::ResponseHeaderCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    HttpResponse *response = (HttpResponse *)userp;
    response->headers.push_back((char *)contents);
    // LOGW("ResponseHeaderCallback::%s, size:%d, nmemb:%d", (char *)contents, size, nmemb);
    return size * nmemb;
}
