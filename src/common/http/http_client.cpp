#include "http_client.h"
#include "ld_log.h"
extern "C" {
#include <stdio.h>
#include <unistd.h>
}

using namespace Net;

HttpClient::HttpClient() {
    curl_ = curl_easy_init();
}

HttpClient::~HttpClient() {
    LOGD("HttpClient::~HttpClient()");
    if (curl_ != nullptr) {
        curl_easy_cleanup(curl_);
    }

    if (header_list_ != nullptr) {
        curl_slist_free_all(header_list_);
    }

    if (post_ != nullptr) {
        curl_formfree(post_);
    }
}

int HttpClient::SendGetRequest(const std::string &url, std::vector<std::string> header_lst, std::string &response_str, int timeout,
                               const std::string &cert_file) {
    std::string response;
    if (!curl_) {
        LOGD("curl init fail");
        return -1;
    }

    for (auto head_str : header_lst) {
        header_list_ = curl_slist_append(header_list_, head_str.c_str());
    }

    header_list_ = curl_slist_append(header_list_, "Content-Type:application/json; charset = UTF-8");
    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_list_);

    curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl_, CURLOPT_POST, 0L);
    curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);                 // 多线程设置该参数避免域名解析异常导致crash,但如果域名解析失败会长时间卡顿
    curl_easy_setopt(curl_, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl_, CURLOPT_WRITEDATA, &response);

    CURLcode res = curl_easy_perform(curl_); // 同步阻塞
    if (res != CURLE_OK) {
        LOGD("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        return -1;
    }
    response_str = response;
    return 0;
}

int HttpClient::SendPostRequest(const std::string &url, std::vector<std::string> header_lst, const std::string &request_str,
                                std::string &response_str, int timeout, const std::string &cert_file) {
    LOGD("SendPostRequest");
    std::string response;
    if (!curl_) {
        LOGE("curl init fail");
        return -1;
    }

    for (auto head_str : header_lst) {
        header_list_ = curl_slist_append(header_list_, head_str.c_str());
    }
    header_list_ = curl_slist_append(header_list_, "Content-Type:application/json; charset = UTF-8");

    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_list_);
    curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl_, CURLOPT_POST, 1L);
    curl_easy_setopt(curl_, CURLOPT_POSTFIELDS, request_str.c_str());
    curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl_, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl_, CURLOPT_WRITEDATA, &response);

    CURLcode res = curl_easy_perform(curl_); // 同步阻塞
    if (res != CURLE_OK) {
        LOGE("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        return -1;
    }

    long responseCode = 0;
    curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &responseCode);
    LOGD("got CURLINFO_RESPONSE_CODE: %d", responseCode);
    if (responseCode >= 200 && responseCode < 300) {
        response_str = response;
        return 0;
    } else {
        LOGE("response code not 200 series, download failed");
        return -1;
    }
    return 0;
}

int HttpClient::SendPostFromRequest(const std::string &url, std::vector<std::string> header_lst, std::map<std::string, std::string> request_form,
                                    std::string &response_str, int timeout, const std::string &cert_file) {
    std::string response;
    if (!curl_) {
        LOGE("curl init fail");
        return -1;
    }

    for (auto head_str : header_lst) {
        header_list_ = curl_slist_append(header_list_, head_str.c_str());
    }
    header_list_ = curl_slist_append(header_list_, "Content-Type:multipart/form-data; boundary=something");

    struct curl_httppost *last = NULL;
    for (const auto &iter : request_form) {
        curl_formadd(&post_, &last, CURLFORM_PTRNAME, iter.first.c_str(), CURLFORM_PTRCONTENTS, iter.second.c_str(), CURLFORM_END);
    }

    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_list_);
    curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl_, CURLOPT_POST, 1L);
    curl_easy_setopt(curl_, CURLOPT_HTTPPOST, post_);
    curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl_, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl_, CURLOPT_WRITEDATA, &response);

    CURLcode res = curl_easy_perform(curl_); // 同步阻塞
    if (res != CURLE_OK) {
        LOGE("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        return -1;
    }

    long responseCode = 0;
    curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &responseCode);
    LOGD("got CURLINFO_RESPONSE_CODE: %d", responseCode);
    if (responseCode >= 200 && responseCode < 300) {
        response_str = response;
        return 0;
    } else {
        LOGE("response code not 200 series, download failed");
        return -1;
    }
}

int HttpClient::UploadFromData(const std::string &url, std::vector<std::string> header_lst, const char *data, long len, std::map<std::string, std::string> request_form,
                               std::string &response_str, int timeout, const std::string &cert_file) {
    if (is_stop_) {
        LOGD("is_stop_ is true");
        return -1;
    }

    LOGD("upload url: %s", url.c_str());
    std::string response;
    if (!curl_) {
        LOGE("curl init fail");
        return -1;
    }

    if (len < 0) {
        LOGE("file size error: buff is empty");
        return -1;
    }

    post_status_ = true;

    for (auto head_str : header_lst) {
        header_list_ = curl_slist_append(header_list_, head_str.c_str());
    }
    header_list_ = curl_slist_append(header_list_, "Content-Type:multipart/form-data; boundary=something");

    struct curl_httppost *post = NULL;
    struct curl_httppost *last = NULL;
    if (!request_form.empty()) {
        for (auto &[k, v] : request_form) {
            curl_formadd(&post, &last, CURLFORM_COPYNAME, k.c_str(), CURLFORM_COPYCONTENTS, v.c_str(), CURLFORM_END);
        }
    }
    curl_formadd(&post, &last,
                 CURLFORM_PTRNAME, "file",
                 CURLFORM_BUFFER, "file",
                 CURLFORM_BUFFERPTR, data,
                 CURLFORM_BUFFERLENGTH, len,
                 CURLFORM_END);

    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_list_);
    curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
    // // 设置最大上传速度
    // curl_easy_setopt(curl_, CURLOPT_MAX_SEND_SPEED_LARGE, 1024L); // 限制为每秒1KB
    curl_easy_setopt(curl_, CURLOPT_HTTPPOST, post);
    curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT, 60L); // 设置连接超时时间 10S
    curl_easy_setopt(curl_, CURLOPT_NOPROGRESS, 0L);
    if (timeout > 0) {
        curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl_, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    }
    // 60s内每一秒传输数据都不超过10字节，则断开连接
    // curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_LIMIT, 10);
    // curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_TIME, 60);
    curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl_, CURLOPT_XFERINFOFUNCTION, &uploadProgressCallbackWrapper); // 无数据传输时，间隔1s调用一次，在回调中设置返回1，中止上传
    curl_easy_setopt(curl_, CURLOPT_XFERINFODATA, this);
    curl_easy_setopt(curl_, CURLOPT_WRITEDATA, &response);

    if (is_stop_) {
        LOGD("is_stop_ is true");
        return -1;
    }

    CURLcode res = curl_easy_perform(curl_); // 同步阻塞
    int ret = -1;
    long responseCode = 0;
    if (res == CURLE_OK) {
        curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &responseCode);
        LOGD("got CURLINFO_RESPONSE_CODE: %d", responseCode);
        if (responseCode >= 200 && responseCode < 300) {
            response_str = response;
            ret = 0;
        } else {
            LOGE("response code not 200 series, download failed");
        }
    } else {
        LOGE("curl_easy_perform() failed: %s", curl_easy_strerror(res));
    }

    post_status_ = false;
    return ret;
}

int HttpClient::UploadFromFile(const std::string &url, std::vector<std::string> header_lst, const std::string &file_path, std::map<std::string, std::string> request_form,
                               std::string &response_str, int timeout, const std::string &cert_file) {
    if (is_stop_) {
        LOGD("is_stop_ is true");
        return -1;
    }

    LOGD("upload file: %s", file_path.c_str());
    std::string response;
    if (curl_ == nullptr) {
        LOGE("curl init fail");
        return -1;
    }

    if (access(file_path.c_str(), F_OK | R_OK) != 0) {
        LOGE("file not exist or no read permission: %s", file_path.c_str());
        return -1;
    }

    post_status_ = true;

    for (auto head_str : header_lst) {
        header_list_ = curl_slist_append(header_list_, head_str.c_str());
    }
    header_list_ = curl_slist_append(header_list_, "Content-Type:multipart/form-data; boundary=something");

    struct curl_httppost *post = NULL;
    struct curl_httppost *last = NULL;
    if (!request_form.empty()) {
        for (auto &[k, v] : request_form) {
            curl_formadd(&post, &last, CURLFORM_COPYNAME, k.c_str(), CURLFORM_COPYCONTENTS, v.c_str(), CURLFORM_END);
        }
    }
    curl_formadd(&post, &last, CURLFORM_COPYNAME, "file", CURLFORM_FILE, file_path.c_str(), CURLFORM_END);

    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_list_);
    curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
    // // 设置最大上传速度
    // curl_easy_setopt(curl_, CURLOPT_MAX_SEND_SPEED_LARGE, 1024L); // 限制为每秒1KB
    curl_easy_setopt(curl_, CURLOPT_HTTPPOST, post);
    curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT, 60L); // 设置连接超时时间 10S
    curl_easy_setopt(curl_, CURLOPT_NOPROGRESS, 0L);
    if (timeout > 0) {
        curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl_, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    }
    // 60s内每一秒传输数据都不超过10字节，则断开连接
    // curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_LIMIT, 10);
    // curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_TIME, 60);
    curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl_, CURLOPT_XFERINFOFUNCTION, &uploadProgressCallbackWrapper);
    curl_easy_setopt(curl_, CURLOPT_XFERINFODATA, this);
    curl_easy_setopt(curl_, CURLOPT_WRITEDATA, &response);

    if (is_stop_) {
        LOGD("is_stop_ is true");
        return -1;
    }

    CURLcode res = curl_easy_perform(curl_); // 同步阻塞
    int ret = -1;
    long responseCode = 0;
    if (res == CURLE_OK) {
        curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &responseCode);
        LOGD("got CURLINFO_RESPONSE_CODE: %d", responseCode);
        if (responseCode >= 200 && responseCode < 300) {
            response_str = response;
            ret = 0;
        } else {
            LOGE("response code not 200 series, download failed");
        }
    } else {
        LOGE("curl_easy_perform() failed: %s", curl_easy_strerror(res));
    }

    post_status_ = false;
    return ret;
}

int HttpClient::DownloadFile(const std::string &url, std::vector<std::string> header_lst, const std::string &file_path, int timeout,
                             const std::string &cert_file) {
    if (is_stop_) {
        LOGD("is_stop_ is true");
        return -1;
    }

    LOGD("download file: %s", file_path.c_str());
    if (!curl_) {
        LOGD("curl init fail");
        return -1;
    }

    if (access(file_path.c_str(), F_OK | R_OK) != 0) {
        LOGD("file not exist: %s", file_path.c_str());
        return -1;
    }

    down_status_ = true;

    ftp_file_stu_.filename = file_path;

    for (auto head_str : header_lst) {
        header_list_ = curl_slist_append(header_list_, head_str.c_str());
    }

    curl_easy_setopt(curl_, CURLOPT_HTTPHEADER, header_list_);
    curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT, 60L); // 设置连接超时时间 10S
    curl_easy_setopt(curl_, CURLOPT_NOPROGRESS, 0L);
    if (timeout > 0) {
        curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl_, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    }
    // 60s内每一秒传输数据都不超过10字节，则断开连接
    // curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_LIMIT, 10);
    // curl_easy_setopt(curl_, CURLOPT_LOW_SPEED_TIME, 60);
    curl_easy_setopt(curl_, CURLOPT_WRITEFUNCTION, &writeFileData);
    curl_easy_setopt(curl_, CURLOPT_XFERINFOFUNCTION, &downloadProgressCallbackWrapper);
    curl_easy_setopt(curl_, CURLOPT_XFERINFODATA, this);
    curl_easy_setopt(curl_, CURLOPT_WRITEDATA, &ftp_file_stu_);

    if (is_stop_) {
        LOGD("is_stop_ is true");
        return -1;
    }

    LOGD("curl_easy_perform: %s", file_path.c_str());
    CURLcode res = curl_easy_perform(curl_); // 同步阻塞
    int ret = -1;
    long responseCode = 0;
    if (res == CURLE_OK) {
        curl_easy_getinfo(curl_, CURLINFO_RESPONSE_CODE, &responseCode);
        LOGD("got CURLINFO_RESPONSE_CODE: %d", responseCode);
        if (responseCode >= 200 && responseCode < 300) {
            ret = 0;
        } else {
            LOGE("response code not 200 series, download failed");
        }
    } else {
        LOGE("curl_easy_perform() failed: %s", curl_easy_strerror(res));
    }

    down_status_ = false;
    ftp_file_stu_.stream.close();
    return ret;
}
