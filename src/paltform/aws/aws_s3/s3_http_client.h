#include "http_client.h"
#include <memory>

namespace AwsS3 {

struct S3Param
{
    std::string url;
    std::string key;
    std::string policy;
    std::string algorithm;
    std::string credential;
    std::string date;
    std::string signature;
};

struct S3StsParam
{
    std::string category;       //s3文件服务 桶名称
    std::string sub_category;   //s3文件服务 子目录
    std::string file_name;      //s3文件服务 文件路径如 2024-08-24/test.log
};


class S3HttpClient{
public:
    S3HttpClient();
    ~S3HttpClient() {
        http_client_ptr_->StopRequest();
    };
    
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
    bool UploadFile(S3Param s3_data, const char* data, long len, std::string & response, int timeout = 0);

    /**
     * @brief 
     * @param s3_data 参数
     * @param file_path 上传文件路径
     * @param response 
     * @param timeout 为0 会自动计算超时时间（按照每秒10kb计算超时）
     * @return true 
     * @return false 
     */
    bool UploadFile(S3Param s3_data, const std::string& file_path, std::string & response, int timeout = 0);

    bool DownloadFile(const std::string & url, const std::string& file_path, int timeout = 0);

    void RegisterUploadProgress(std::function<void(int)> call_back);

    void RegisterDownLoadProgress(std::function<void(int)> call_back);

    void Stop();

    void RsetStop();
private:
    std::shared_ptr<Net::HttpClient> http_client_ptr_    {nullptr};
};

}