#pragma once

/**
 * @file http_client.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief http_client 基础类
 * @version 0.1
 * @date 2024-07-24
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include "http_client.h"
#include <curl/curl.h>
#include <string>
#include <vector>
#include <map>
#include <functional>
#include <fstream>
#include <iostream>
#include <mutex>
#include <atomic>
#include "ld_log.h"

namespace Net
{

struct FtpFile {
    std::string filename;
    std::ofstream stream;
};

// libcurl 支持 https，需要验证当前库是否支持SSL
class HttpClient {
public:
    HttpClient(/* args */);
    ~HttpClient();

    /**
     * @brief GETquery 请求
     * @param url           请求URL
     * @param header_lst    请求头
     * @param response_str  返回结果
     * @param cert_file     证书文件(针对https请求有效)
     * @return int          code 0-成功， 其他-失败
     */
    int SendGetRequest(const std::string& url, std::vector<std::string> header_lst, std::string& response_str, int timeout,
                        const std::string& cert_file = "");

    /**
     * @brief Post string 请求
     * @param url           请求URL
     * @param header_lst    请求头
     * @param request_str   请求内容
     * @param response_str  返回结果
     * @param cert_file     证书文件(针对https请求有效)
     * @return int          code 0-成功， 其他-失败    
     */
    int SendPostRequest(const std::string& url, std::vector<std::string> header_lst, const std::string& request_str,
                        std::string& response_str, int timeout, const std::string& cert_file = "");

    /**
     * @brief    Post from 请求           
     * @param url           请求URL
     * @param header_lst    请求头
     * @param request_form  请求内容
     * @param response_str  返回结果
     * @param cert_file     证书文件(针对https请求有效)
     * @return int          code 0-成功， 其他-失败
     */
    int SendPostFromRequest(const std::string& url, std::vector<std::string> header_lst, std::map<std::string, std::string> request_form, 
                        std::string& response_str, int timeout, const std::string& cert_file = "");

    /**
     * @brief 上传文件(表单格式)
     * @param url           请求URL
     * @param header_lst    请求头
     * @param data          文件数据
     * @param len           数据长度
     * @param request_form  请求内容
     * @param response_str  返回结果
     * @param cert_file     证书文件(针对https请求有效)
     * @return int          code 0-成功， 其他-失败
     */
    int UploadFromData(const std::string& url, std::vector<std::string> header_lst, const char* data, long len, std::map<std::string, std::string> request_form, 
                        std::string& response_str, int timeout = 180, const std::string& cert_file = "");

    
    /**
     * @brief 上传文件(表单格式)
     * @param url           请求URL
     * @param header_lst    请求头
     * @param file_path     文件路径
     * @param request_form  请求内容
     * @param response_str  返回结果
     * @param cert_file     证书文件(针对https请求有效)
     * @return int          code 0-成功， 其他-失败
     */
    int UploadFromFile(const std::string& url, std::vector<std::string> header_lst, const std::string& file_path, std::map<std::string, std::string> request_form, 
                        std::string& response_str, int timeout = 180, const std::string& cert_file = "");

    /**
     * @brief  下载文件     
     * @param url           请求URL
     * @param header_lst    请求头
     * @param file_path     文件路径
     * @param cert_file     证书文件(针对https请求有效)
     * @return int           code 0-成功， 其他-失败
     */
    int DownloadFile(const std::string& url, std::vector<std::string> header_lst, const std::string& file_path, int timeout = 180,
                        const std::string& cert_file = "");


    /**
     * @brief 停止当前操作
     */
    void CurlStop() {
        is_stop_ = true;
    }

    void CurlStart() {
        is_stop_ = false;
    }

    /**
     * @brief 获取上传状态
     */
    bool GetPostStatus() { 
        return post_status_.load();
    }

    /**
     * @brief 获取下载状态
     */
    bool GetDownLoadStatus() { 
        return down_status_.load();
    }

    /**
     * @brief 注册下载进度回调函数
     * @param callback 
     */
    void RegisterDownloadProgressCallback(std::function<void(int)> &callback) {
        download_progress_callback_ = std::move(callback);
    }

    /**
     * @brief 注册上传进度回调函数
     * @param callback
     */
    void RegisterUploadProgressCallback(std::function<void(int)> &callback) {
        upload_progress_callback_ = std::move(callback);
    }

private:
    static size_t WriteCallback(void *contents, size_t size, size_t nmemb, void *userp) {
        size_t real_size = size * nmemb;
        std::string *str = static_cast<std::string *>(userp);
        str->append(static_cast<char *>(contents), real_size);

        return real_size;
    }

    static size_t writeFileData(void *buffer, size_t size, size_t nmemb, void *stream) {
        struct FtpFile *out = (struct FtpFile *)stream;

        if (out) {
            out->stream.open(out->filename.c_str(), std::ios::out | std::ios::binary | std::ios::app);
            if (out->stream) {
                out->stream.write((const char *)buffer, nmemb);
                out->stream.close();
            } else {
                std::cout << "writeFileData fail" << std::endl;
            }
        }
        return nmemb;
    }

    static int uploadProgressCallbackWrapper(void *client, curl_off_t dl_total, curl_off_t dl_now, curl_off_t ul_total, curl_off_t ul_now) {
        auto http_client = static_cast<HttpClient *>(client);
        if (http_client->upload_progress_callback_) {
            if (ul_total > 0) {
                uint32_t progress = 1 + ul_now * 100 / ul_total;
                if (progress >= 100)
                    progress = 99;
                http_client->upload_progress_callback_(progress);
            }
        }
        if (http_client->is_stop_) {
            return 1;
        }

        return 0;
    }

    static int downloadProgressCallbackWrapper(void* client, curl_off_t dl_total, curl_off_t dl_now, curl_off_t ul_total, curl_off_t ul_now)
    {
        auto http_client = static_cast<HttpClient*>(client);
        if (http_client->download_progress_callback_) {
            if (dl_total > 0) {
                // TODO:offset偏移量，断点续传
                int64_t dtotal = (int64_t)(dl_total + http_client->offset_);
                int64_t dnow = (int64_t)(dl_now + http_client->offset_);
                uint32_t progress = dnow * 100 / dtotal;
                progress = progress >= 100 ? 100 : progress;
                static int64_t last_dnow = 0;
                
                if (last_dnow != dnow) {
                    last_dnow = dnow;
                    LOGD("download package progress [%ld]/[%ld], dl_total[%ld], dl_now[%ld], progress = %d%%", dnow, dtotal, dl_total, dl_now, progress);
                }
                http_client->download_progress_callback_(progress);
            }
        }

        if (http_client->is_stop_) {
            return 1;
        }

        return 0;
    }
    
    /**
     * @brief 打印 curl 版本信息
     * 
     * @return int 
     */
    int printCurlVertest();
    
private:
    std::mutex mutex_;

    std::atomic<bool> is_stop_          {false};
    std::atomic<bool> post_status_      {false};
    std::atomic<bool> down_status_      {false};
    FtpFile ftp_file_stu_;

    std::function<void(int)> download_progress_callback_;
    std::function<void(int)> upload_progress_callback_;

    curl_off_t offset_ {0};
};

}
