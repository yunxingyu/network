#pragma once
#include "http_client.h"
#include <memory>

namespace AwsS3 {

struct S3Param {
    uint64_t expiration_time;   // 欲链接获取时间
    std::string filename;       // 文件名字
    std::string url;            // 上传的预链接
    std::string data;           // 下载的预链接
    std::string key;            // 文件的路径
    std::string policy;         // 预签名权限
    std::string algorithm;      // 固定为"AWS4-HMAC-SHA256"
    std::string credential;     // AWSAccessKeyId/"YYYYMMDD"/region/service(s3)/aws4_request
    std::string date;           // 请求时间戳
    std::string signature;      // HMAC-SHA256 signing key = HMAC-SHA256(HMAC-SHA256(HMAC-SHA256(HMAC-SHA256("AWS4" + "<YourSecretAccessKey>","20130524"),"us-east-1"),"s3"),"aws4_request")

    S3Param() : expiration_time(0), filename(""), url(""), data(""), key(""), policy(""), algorithm(""), credential(""), date(""), signature("") {}
};

struct S3StsParam
{
    std::string category;       //s3文件服务 桶名称
    std::string sub_category;   //s3文件服务 子目录
    std::string file_name;      //s3文件服务 文件路径如 2024-08-24/test.log
    std::string file_type;      //s3文件类型 地图、路径、区域、割草记录、日志
};


class S3HttpClient{
public:
    S3HttpClient();
    ~S3HttpClient() {};
    
    /**
     * @brief 
     * @param s3_data 参数
     * @param data 上传字节数据
     * @param len 上传数据长度
     * @param response 
     * @param timeout 为0 会自动计算超时时间（按照每秒10kb计算超时）
     * @return true 
     * @return false 
     */
    bool UploadFile(S3Param s3_data, const char* data, long len, std::string & response, int timeout = 0, std::function<void(int)> call_back = std::function<void(int)>());

    /**
     * @brief 
     * @param s3_data 参数
     * @param file_path 上传文件路径
     * @param response 
     * @param timeout 为0 会自动计算超时时间（按照每秒10kb计算超时）
     * @return true 
     * @return false 
     */
    bool UploadFile(S3Param s3_data, const std::string& file_path, std::string & response, int timeout = 0, std::function<void(int)> call_back = std::function<void(int)>());

    bool DownloadFile(const std::string & url, const std::string& file_path, int timeout = 0, std::function<void(int)> call_back = std::function<void(int)>());

    /**
     * @brief 获取上传任务状态
     * 
     * @return true 有上传任务
     * @return false 
     */
    bool GetPostStatus();

    /**
     * @brief 获取下载任务状态
     * 
     * @return true 
     * @return false 
     */
    bool GetDownLoadStatus();

    /**
     * @brief 结束当前传输任务
     * 
     */
    void CurlStop();

    /**
     * @brief 拉起传输任务
     * 
     */
    void CurlStart();

private:
    Net::HttpClient http_client_;
};

}