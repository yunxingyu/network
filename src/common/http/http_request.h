// A http/https client based on libcurl with ssl support
// Author: Gavin Guo
// CopyRight: LDROBOT
// Date: 2023-10-09

#pragma once

#include <curl/curl.h>
#include <functional>
#include <string>
#include <vector>
#include <atomic>
#include <map>

typedef struct
{
    int32_t status_code;
    std::string body;
    std::vector<std::string> headers;

    void Reset() {
        status_code = 0;
        body.clear();
        headers.clear();
    }
} HttpResponse;

/**
 * @brief HttpRequest class provides a simple interface for making HTTP requests.
 */
class HttpRequest {
public:
    /**
     * @brief Constructs a new HttpRequest object.
     */
    HttpRequest();

    /**
     * @brief Destroys the HttpRequest object.
     */
    ~HttpRequest();

    /**
     * @brief Sets the SSL certificate authority path.
     *
     * @param ca_path The path to the SSL certificate authority.
     * @return int32_t Returns 0 on success, or a negative error code on failure.
     */
    int32_t SetSslCa(const char *ca_path);

    /**
     * @brief Adds a header to the HTTP request.
     *
     * @param header The header to add.
     * @return int32_t Returns the number of headers added on success, or 0 on failure.
     */
    int32_t AddHeader(const char *header);

    /**
     * @brief Resets all headers previously added to the HTTP request.
     */
    void ResetHeaders();

    /**
     * @brief Sets the timeout for the HTTP request.
     *
     * @param timeout_sec The timeout in milliseconds.
     */
    void SetTimeout(int32_t timeout_sec);

    /**
     * @brief Sends an HTTP GET request to the specified URL.
     *
     * @param url The URL to send the GET request to.
     * @param response The HttpResponse object to store the response. if NULL, the response will be discarded.
     * @return int32_t Returns 0 on success, or a negative error code on failure.
     */
    int32_t Get(const char *url, HttpResponse *response);

    /**
     * @brief Sends an HTTP POST request to the specified URL with the specified data.
     *
     * @param url The URL to send the POST request to.
     * @param str The str to send in the POST request.
     * @param response The HttpResponse object to store the response. if NULL, the response will be discarded.
     * @return int32_t Returns 0 on success, or a negative error code on failure.
     */
    int32_t Post(const char *url, const char *str, HttpResponse *response);

    /**
     * @brief Sends an HTTP POST request to the specified URL with the specified data.
     *
     * @param url The URL to send the POST request to.
     * @param data The data to send in the POST request.
     * @param data_size The size of the data to send.
     * @param response The HttpResponse object to store the response. if NULL, the response will be discarded.
     * @return int32_t Returns 0 on success, or a negative error code on failure.
     */
    int32_t Post(const char *url, const uint8_t *data, int32_t data_size, HttpResponse *response, std::vector<std::string> header_lst, 
        int32_t timeout_sec = 30, int32_t connect_timeout_sec = 20);

    int32_t Post(const std::string &url, std::vector<std::string> header_lst, const std::string &file_path, std::map<std::string, std::string> request_form);

    /**
     * @brief Uploads a file to the specified URL.
     *
     * @param url The URL to upload the file to.
     * @param file_path The path to the file to upload.
     * @param file_type The type of the data to upload. NULL to use auto detection, or "application/octet-stream" to force binary mode.
     * @param response The HttpResponse object to store the response. if NULL, the response will be discarded.
     * @return int32_t Returns 0 on success, or a negative error code on failure.
     */
    int32_t Upload(const char *url, const char *file_path, const char *file_type, HttpResponse *response);

    /**
     * @brief Uploads data to the specified URL.
     *
     * @param url The URL to upload the data to.
     * @param data The data to upload.
     * @param data_size The size of the data to upload.
     * @param file_name The remote file name of the data.
     * @param file_type The type of the data to upload. NULL to use auto detection, or "application/octet-stream" to force binary mode.
     * @param response The HttpResponse object to store the response. if NULL, the response will be discarded.
     * @return int32_t Returns 0 on success, or a negative error code on failure.
     */
    int32_t Upload(const char *url, const uint8_t *data, int32_t data_size, const char *file_name, const char *file_type, HttpResponse *response);
    int32_t DownloadFile(const char *url, const char *destFile, std::function<void(curl_off_t dl_total, curl_off_t dl_now)> cb);
    int32_t Put(char *url, const uint8_t *data, int data_size, HttpResponse *response);
    void ResetCurl();

    /**
     * @brief 中断退出
     *
     */
    void CurlStop() { stop_flag_ = true; }
    
    void CurlStart() { stop_flag_ = false; }

    bool GetPostStatus() { return post_status_.load(); }

    bool GetDownLoadStatus() { return down_status_.load(); }

private:
    /**
     * @brief Prepares the HTTP request.
     *
     * @param url The URL to send the request to.
     * @param response The HttpResponse object to store the response.
     * @param type The type of the request (0 for GET, 1 for POST, 2 for FILE).
     */
    void PrepareRequest(const char *url, HttpResponse *response);

    /**
     * @brief Callback function for writing the HTTP response body.
     *
     * @param contents The response body.
     * @param size The size of each element in the response body.
     * @param nmemb The number of elements in the response body.
     * @param userp A pointer to the HttpResponse object.
     * @return size_t The size of the response body.
     */
    static size_t ResponseWriteCallback(void *contents, size_t size, size_t nmemb, void *userp);

    /**
     * @brief Callback function for writing the HTTP response headers.
     *
     * @param contents The response headers.
     * @param size The size of each element in the response headers.
     * @param nmemb The number of elements in the response headers.
     * @param userp A pointer to the HttpResponse object.
     * @return size_t The size of the response headers.
     */
    static size_t ReadDataCallBack(void *contents, size_t size, size_t nmemb, void *userp);
    static size_t ResponseHeaderCallback(void *contents, size_t size, size_t nmemb, void *userp);
    static size_t HttpCurlDownloadFile_write_data_cb(void *ptr, size_t size, size_t nmemb, FILE *stream);
    static size_t WriteCallback(void *contents, size_t size, size_t nmemb, void *userp);
    static size_t ReadCallback(void *ptr, size_t size, size_t nmemb, void *stream);
    static int HttpCurlDownloadFile_progress_func_cb(void *bar,
                                                     curl_off_t t, /* dltotal */
                                                     curl_off_t d, /* dlnow */
                                                     curl_off_t ultotal,
                                                     curl_off_t ulnow);
    static int UploadProgressCallBack(void *client, curl_off_t dl_total, curl_off_t dl_now, curl_off_t ul_total, curl_off_t ul_now);
    static std::atomic<bool> stop_flag_;
    static std::atomic<bool> post_status_;
    static std::atomic<bool> down_status_;
    CURL *curl_;                      /**< The CURL object used for making HTTP requests. */
    int32_t timeout_sec_;             /**< The timeout for the HTTP request in seconds. */
    struct curl_slist *header_chunk_; /**< The list of headers for the HTTP request. */
    int32_t header_count_;            /**< The number of headers in the HTTP request. */
};