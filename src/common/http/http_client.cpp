#include "http_client.h"
#include "ld_log.h"
#include "date_time.h"
#include <mutex>
extern "C" {
#include <stdio.h>
#include <unistd.h>
}

using namespace Net;

/**
 * @brief 检查 URL 是否为 HTTPS（不区分大小写）
 * @param url URL 字符串
 * @return true-是 HTTPS，false-否则
 * @note 使用 compare() 方法比 find() 更高效，因为只比较前缀部分，不需要搜索整个字符串
 */
static bool IsHttpsUrl(const std::string& url) {
    const std::string https_prefix = "https://";
    if (url.length() < https_prefix.length()) {
        return false;
    }
    
    return url.compare(0, https_prefix.length(), https_prefix) == 0 ||
           url.compare(0, https_prefix.length(), "HTTPS://") == 0;
}

/**
 * @brief 配置 TLS 选项（兼容性版本）
 * @param curl curl 句柄
 * @param cert_file CA 证书文件路径（可选，如果为空则使用系统默认证书）
 * @return 0-成功，-1-失败
 * @note 使用 curl 默认 TLS 设置，仅配置证书文件（如果提供）
 */
static int ConfigureTls(CURL *curl, const std::string &cert_file) {
    if (curl == nullptr) {
        return -1;
    }

    // 如果提供了证书文件，使用它来验证服务器证书
    if (!cert_file.empty()) {
        CURLcode res = curl_easy_setopt(curl, CURLOPT_CAINFO, cert_file.c_str());
        if (res != CURLE_OK) {
            LOGE("Failed to set CA certificate file: %s", curl_easy_strerror(res));
            return -1;
        }
        LOGD("Using CA certificate file: %s", cert_file.c_str());
    }

    // 启用证书验证（使用 curl 默认 TLS 版本，保证兼容性）
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);

    return 0;
}

/** libcurl 全局初始化：多线程场景必须显式且只初始化一次 */
static bool EnsureCurlGlobalInit() {
    static std::once_flag g_curl_init_once;
    static bool g_curl_init_ok = false;
    std::call_once(g_curl_init_once, []() {
        CURLcode code = curl_global_init(CURL_GLOBAL_DEFAULT);
        g_curl_init_ok = (code == CURLE_OK);
        if (!g_curl_init_ok) {
            LOGE("curl_global_init failed: %d", static_cast<int>(code));
        }
    });
    return g_curl_init_ok;
}

HttpClient::HttpClient() {
    EnsureCurlGlobalInit();
    printCurlVertest();
}

HttpClient::~HttpClient() {}

int HttpClient::SendGetRequest(const std::string &url, std::vector<std::string> header_lst, std::string &response_str, int timeout,
                               const std::string &cert_file) {
    if (!EnsureCurlGlobalInit()) {
        return -1;
    }
    std::string response;
    CURL *curl = nullptr;
    curl = curl_easy_init();
    if (curl == nullptr) {
        LOGD("curl init fail");
        return -1;
    }

    struct curl_slist* header_list = nullptr;
    for (auto head_str : header_lst) {
        header_list = curl_slist_append(header_list, head_str.c_str());
    }
    header_list = curl_slist_append(header_list, "Content-Type:application/json; charset = UTF-8");

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    
    // 如果是 HTTPS 请求，配置 TLS（使用兼容性配置）
    if (IsHttpsUrl(url)) {
        if (ConfigureTls(curl, cert_file) != 0) {
            LOGE("Failed to configure TLS for HTTPS request");
            curl_easy_cleanup(curl);
            return -1;
        }
    }
    
    curl_easy_setopt(curl, CURLOPT_POST, 0L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);                 // 多线程设置该参数避免域名解析异常导致crash,但如果域名解析失败会长时间卡顿
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_CAINFO, "/etc/ssl/certs/ca-certificates.crt");

    CURLcode res = curl_easy_perform(curl); // 同步阻塞
    if (res != CURLE_OK) {
        LOGD("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        curl_easy_cleanup(curl);
        return -1;
    }
    response_str = response;
    curl_easy_cleanup(curl);
    return 0;
}

int HttpClient::SendPostRequest(const std::string &url, std::vector<std::string> header_lst, const std::string &request_str,
                                std::string &response_str, int timeout, const std::string &cert_file) {
    if (!EnsureCurlGlobalInit()) {
        return -1;
    }
    LOGD("SendPostRequest");
    std::string response;

    CURL *curl = nullptr;
    curl = curl_easy_init();
    if (curl == nullptr) {
        LOGD("curl init fail");
        return -1;
    }

    struct curl_slist* header_list = nullptr;
    for (auto head_str : header_lst) {
        header_list = curl_slist_append(header_list, head_str.c_str());
    }
    header_list = curl_slist_append(header_list, "Content-Type:application/json; charset = UTF-8");

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    
    // 如果是 HTTPS 请求，配置 TLS（使用兼容性配置）
    if (IsHttpsUrl(url)) {
        if (ConfigureTls(curl, cert_file) != 0) {
            LOGE("Failed to configure TLS for HTTPS request");
            curl_easy_cleanup(curl);
            return -1;
        }
    }
    
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request_str.c_str());
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_CAINFO, "/etc/ssl/certs/ca-certificates.crt");

    CURLcode res = curl_easy_perform(curl); // 同步阻塞
    if (res != CURLE_OK) {
        LOGE("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        if (res == CURLE_SSL_CONNECT_ERROR) {
            long ssl_verify_result = 0;
            curl_easy_getinfo(curl, CURLINFO_SSL_VERIFYRESULT, &ssl_verify_result);
            LOGE("SSL connect error verify_result: %ld", ssl_verify_result);
        }
        curl_easy_cleanup(curl);
        return -1;
    }

    int ret = -1;
    long responseCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &responseCode);
    LOGD("got CURLINFO_RESPONSE_CODE: %d", responseCode);
    if (responseCode >= 200 && responseCode < 300) {
        response_str = response;
        ret = 0;
    } else {
        LOGE("response code not 200 series, download failed");
    }
    curl_easy_cleanup(curl);
    return ret;
}

int HttpClient::SendPostFromRequest(const std::string &url, std::vector<std::string> header_lst, std::map<std::string, std::string> request_form,
                                    std::string &response_str, int timeout, const std::string &cert_file) {
    if (!EnsureCurlGlobalInit()) {
        return -1;
    }
    std::string response;
    CURL *curl = nullptr;
    curl = curl_easy_init();
    if (curl == nullptr) {
        LOGD("curl init fail");
        return -1;
    }

    struct curl_slist* header_list = nullptr;
    for (auto head_str : header_lst) {
        header_list = curl_slist_append(header_list, head_str.c_str());
    }
    header_list = curl_slist_append(header_list, "Content-Type:multipart/form-data; boundary=something");

    struct curl_httppost *last = nullptr;
    struct curl_httppost* post = nullptr;
    for (const auto &iter : request_form) {
        curl_formadd(&post, &last, CURLFORM_PTRNAME, iter.first.c_str(), CURLFORM_PTRCONTENTS, iter.second.c_str(), CURLFORM_END);
    }

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    
    // 如果是 HTTPS 请求，配置 TLS（使用兼容性配置）
    if (IsHttpsUrl(url)) {
        if (ConfigureTls(curl, cert_file) != 0) {
            LOGE("Failed to configure TLS for HTTPS request");
            curl_easy_cleanup(curl);
            return -1;
        }
    }
    
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPPOST, post);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_CAINFO, "/etc/ssl/certs/ca-certificates.crt");

    CURLcode res = curl_easy_perform(curl); // 同步阻塞
    if (res != CURLE_OK) {
        LOGE("curl_easy_perform() failed: %s", curl_easy_strerror(res));
        curl_easy_cleanup(curl);
        return -1;
    }

    long responseCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &responseCode);
    LOGD("got CURLINFO_RESPONSE_CODE: %d", responseCode);
    if (responseCode >= 200 && responseCode < 300) {
        response_str = response;
        curl_easy_cleanup(curl);
        return 0;
    } else {
        LOGE("response code not 200 series, download failed");
        curl_easy_cleanup(curl);
        return -1;
    }
}

int HttpClient::UploadFromData(const std::string &url, std::vector<std::string> header_lst, const char *data, long len, std::map<std::string, std::string> request_form,
                               std::string &response_str, int timeout, const std::string &cert_file) {
    if (!EnsureCurlGlobalInit()) {
        return -1;
    }

    LOGD("upload url: %s", url.c_str());
    if (len < 0) {
        LOGE("file size error: buff is empty");
        return -1;
    }

    std::string response;
    CURL *curl = nullptr;
    curl = curl_easy_init();
    if (curl == nullptr) {
        LOGD("curl init fail");
        return -1;
    }

    struct curl_slist* header_list = nullptr;
    for (auto head_str : header_lst) {
        header_list = curl_slist_append(header_list, head_str.c_str());
    }
    header_list = curl_slist_append(header_list, "Content-Type:multipart/form-data; boundary=something");

    post_status_ = true;
    is_stop_ = false;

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

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    
    // 如果是 HTTPS 请求，配置 TLS（使用兼容性配置）
    if (IsHttpsUrl(url)) {
        if (ConfigureTls(curl, cert_file) != 0) {
            LOGE("Failed to configure TLS for HTTPS request");
            curl_easy_cleanup(curl);
            return -1;
        }
    }
    
    curl_easy_setopt(curl, CURLOPT_HTTPPOST, post);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 60L); // 设置连接超时时间 10S
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    if (timeout > 0) {
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    }
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &uploadProgressCallbackWrapper); // 无数据传输时，间隔1s调用一次，在回调中设置返回1，中止上传
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, this);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_CAINFO, "/etc/ssl/certs/ca-certificates.crt");

    if (is_stop_) {
        LOGD("UploadFromFile is_stop_ is true");
        curl_easy_cleanup(curl);
        curl_formfree(post);
        curl_slist_free_all(header_list);
        return -1;
    }

    CURLcode res = curl_easy_perform(curl); // 同步阻塞
    int ret = -1;
    long responseCode = 0;
    if (res == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &responseCode);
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
    curl_easy_cleanup(curl);
    curl_formfree(post);
    curl_slist_free_all(header_list);
    return ret;
}

int HttpClient::UploadFromFile(const std::string &url, std::vector<std::string> header_lst, const std::string &file_path, std::map<std::string, std::string> request_form,
                               std::string &response_str, int timeout, const std::string &cert_file) {
    if (!EnsureCurlGlobalInit()) {
        return -1;
    }

    LOGD("upload file: %s", file_path.c_str());
    std::string response;
    CURL *curl = nullptr;
    curl = curl_easy_init();
    if (curl == nullptr) {
        LOGD("curl init fail");
        return -1;
    }

    if (access(file_path.c_str(), F_OK | R_OK) != 0) {
        LOGE("file not exist or no read permission: %s", file_path.c_str());
        curl_easy_cleanup(curl);
        return -1;
    }

    post_status_ = true;
    is_stop_ = false;

    struct curl_slist* header_list = nullptr;
    for (auto head_str : header_lst) {
        header_list = curl_slist_append(header_list, head_str.c_str());
    }
    header_list = curl_slist_append(header_list, "Content-Type:multipart/form-data; boundary=something");

    struct curl_httppost *post = NULL;
    struct curl_httppost *last = NULL;
    if (!request_form.empty()) {
        for (auto &[k, v] : request_form) {
            curl_formadd(&post, &last, CURLFORM_COPYNAME, k.c_str(), CURLFORM_COPYCONTENTS, v.c_str(), CURLFORM_END);
        }
    }
    curl_formadd(&post, &last, CURLFORM_COPYNAME, "file", CURLFORM_FILE, file_path.c_str(), CURLFORM_END);

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    
    // 如果是 HTTPS 请求，配置 TLS（使用兼容性配置）
    if (IsHttpsUrl(url)) {
        if (ConfigureTls(curl, cert_file) != 0) {
            LOGE("Failed to configure TLS for HTTPS request");
            curl_easy_cleanup(curl);
            return -1;
        }
    }
    
    curl_easy_setopt(curl, CURLOPT_HTTPPOST, post);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 60L); // 设置连接超时时间 10S
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    if (timeout > 0) {
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    }
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &WriteCallback);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &uploadProgressCallbackWrapper);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, this);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_CAINFO, "/etc/ssl/certs/ca-certificates.crt");
    
    if (is_stop_) {
        LOGD("UploadFromFile is_stop_ is true");
        curl_easy_cleanup(curl);
        curl_formfree(post);
        curl_slist_free_all(header_list);
        return -1;
    }

    CURLcode res = curl_easy_perform(curl); // 同步阻塞
    int ret = -1;
    long responseCode = 0;
    if (res == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &responseCode);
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
    curl_easy_cleanup(curl);
    curl_formfree(post);
    curl_slist_free_all(header_list);
    return ret;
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

int HttpClient::DownloadFile(const std::string &url, std::vector<std::string> header_lst, const std::string &file_path, int timeout,
                             const std::string &cert_file) {
    if (!EnsureCurlGlobalInit()) {
        return -1;
    }
    LOGD("url:%s, download file: %s", url.c_str(), file_path.c_str());

    CURL *curl = nullptr;
    curl = curl_easy_init();
    if (curl == nullptr) {
        LOGE("curl init fail");
        return -1;
    }

    offset_ = get_downloaded_file_size(file_path.c_str());
    LOGD("offset_:%d", (int)offset_);

    down_status_ = true;
    is_stop_ = false;

    ftp_file_stu_.filename = file_path;

    struct curl_slist* header_list = nullptr;
    for (auto head_str : header_lst) {
        header_list = curl_slist_append(header_list, head_str.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header_list);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    
    // 如果是 HTTPS 请求，配置 TLS（使用兼容性配置）
    if (IsHttpsUrl(url)) {
        if (ConfigureTls(curl, cert_file) != 0) {
            LOGE("Failed to configure TLS for HTTPS request");
            curl_easy_cleanup(curl);
            return -1;
        }
    }
    
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 60L); // 设置连接超时时间 10S
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    if (timeout > 0) {
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (timeout * 1000)); // 设置超时时间
    }
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 60);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &writeFileData);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &downloadProgressCallbackWrapper);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, this);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ftp_file_stu_);
    curl_easy_setopt(curl, CURLOPT_RESUME_FROM_LARGE, offset_);     // 断点续传
    curl_easy_setopt(curl, CURLOPT_CAINFO, "/etc/ssl/certs/ca-certificates.crt");

    if (is_stop_) {
        LOGD("DownloadFile is_stop_ is true");
        curl_easy_cleanup(curl);
        curl_slist_free_all(header_list);
        return -1;
    }

    CURLcode res = curl_easy_perform(curl); // 同步阻塞
    int ret = -1;
    long responseCode = 0;
    if (res == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &responseCode);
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

    curl_easy_cleanup(curl);
    curl_slist_free_all(header_list);
    return ret;
}

int HttpClient::printCurlVertest() {
    // 获取 curl 版本信息
    const CURLversion version = CURLVERSION_NOW;
    curl_version_info_data* vinfo = curl_version_info(version);

    if (vinfo->version && vinfo->ssl_version && vinfo->libz_version) {
        LOGI("libcurl version:%s, ssl version:%s, zlib version:%s", vinfo->version, vinfo->ssl_version, vinfo->libz_version);
    }

    return 0;
}
