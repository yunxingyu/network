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
#include "curl/curl.h"
#include <string>
#include <vector>
#include <map>
#include <functional>


namespace Net
{

// libcurl 支持 https，需要验证当前库是否支持SSL
class HttpClient
{
private:
    /* data */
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
    int SendGetRequest(const std::string& url, std::vector<std::string> header_lst, std::string& response_str, 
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
                        std::string& response_str, const std::string& cert_file = "");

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
                        std::string& response_str, const std::string& cert_file = "");

    /**
     * @brief 上传文件（文件流）
     * @param url           请求URL
     * @param header_lst    请求头
     * @param file_path     文件路径
     * @param response_str  返回结果
     * @param cert_file     证书文件(针对https请求有效)
     * @return int          code 0-成功， 其他-失败
     */
    int UploadStreamFile(const std::string& url, std::vector<std::string> header_lst, const std::string& file_path, 
                        std::string& response_str, const std::string& cert_file = "");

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
                        std::string& response_str, const std::string& cert_file = "");

    /**
     * @brief  下载文件     
     * @param url           请求URL
     * @param header_lst    请求头
     * @param file_path     文件路径
     * @param cert_file     证书文件(针对https请求有效)
     * @return int           code 0-成功， 其他-失败
     */
    int DownloadFile(const std::string& url, std::vector<std::string> header_lst, const std::string& file_path, 
                        const std::string& cert_file = "");


    /**
     * @brief 停止当前操作
     */
    void StopRequest();

    /**
     * @brief 注册下载进度回调函数
     * @param callback 
     */
    void RegisterDownloadProgressCallback(std::function<void(int)>& callback);

    /**
     * @brief 注册上传进度回调函数
     * @param callback 
     */
    void RegisterUploadProgressCallback(std::function<void(int)>& callback);

private:
    CURL* curl_     {nullptr};
    std::function<void(int)> download_progress_callback_;
    std::function<void(int)> upload_progress_callback_;
};

}
