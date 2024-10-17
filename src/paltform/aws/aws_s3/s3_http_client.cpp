#include "s3_http_client.h"
#include <iostream>
#include <filesystem>
#include "ld_log.h"

namespace fs = std::filesystem;

namespace AwsS3 {

S3HttpClient::S3HttpClient() {
    http_client_ptr_ = std::make_shared<Net::HttpClient>();
}

bool S3HttpClient::UploadFile(S3Param s3_data, const char* data, long len, std::string & response, int timeout)
{
    std::vector<std::string> headers;
    headers.push_back("User-Agent:");
    headers.push_back("Accept:*/*");
    headers.push_back("Accept-Encoding:gzip,deflate,br");
    headers.push_back("Connection:keep-alive");

    std::map<std::string, std::string> form_map;
    form_map["key"] = s3_data.key;
    form_map["policy"] = s3_data.policy;
    form_map["x-amz-algorithm"] = s3_data.algorithm;
    form_map["x-amz-credential"] = s3_data.credential;
    form_map["x-amz-date"] = s3_data.date;
    form_map["x-amz-signature"] = s3_data.signature;

    // 计算超时时间，安装文件大小以每秒最小10kb传输计算
    if(timeout <= 0){
        timeout = len / 10;
    }
    LOGD("upload set timeout= %d, size= %ld", timeout, len);

    int ret = http_client_ptr_->UploadFromData(s3_data.url, headers, data, len, form_map, response, timeout);
    if(ret == 0){
        std::cout << "upload success" << std::endl;
        return true;
    }else {
        std::cout << "upload failed" << std::endl;
        return false;
    }
}

bool S3HttpClient::UploadFile(S3Param s3_data, const std::string& file_path, std::string & response, int timeout)
{
    std::vector<std::string> headers;
    headers.push_back("User-Agent:");
    headers.push_back("Accept:*/*");
    headers.push_back("Accept-Encoding:gzip,deflate,br");
    headers.push_back("Connection:keep-alive");

    std::map<std::string, std::string> form_map;
    form_map["key"] = s3_data.key;
    form_map["policy"] = s3_data.policy;
    form_map["x-amz-algorithm"] = s3_data.algorithm;
    form_map["x-amz-credential"] = s3_data.credential;
    form_map["x-amz-date"] = s3_data.date;
    form_map["x-amz-signature"] = s3_data.signature;

    // 计算超时时间，安装文件大小以每秒最小10kb传输计算
    if(timeout <= 0){
        try{
            fs::path p(file_path);
            timeout = fs::file_size(p) / 10;
            LOGD("upload set timeout= %d, size= %ld", timeout, fs::file_size(p));
        }catch(fs::filesystem_error& e){
            LOGE("get file size failed: %s", e.what());
        }
    }
    LOGD("upload set timeout= %d", timeout);

    int ret = http_client_ptr_->UploadFromFile(s3_data.url, headers, file_path, form_map, response, timeout);
    if(ret == 0){
        std::cout << "upload success" << std::endl;
        return true;
    }else {
        std::cout << "upload failed" << std::endl;
        return false;
    }
}

bool S3HttpClient::DownloadFile(const std::string & url, const std::string& file_path, int timeout)
{
    if(http_client_ptr_ == nullptr){
        LOGE("http client is null");
        return false;
    }
    std::vector<std::string> headers;
    int ret = http_client_ptr_->DownloadFile(url, headers, file_path, timeout);
    if(ret == 0){
        std::cout << "download success" << std::endl;
        return true;
    }else {
        std::cout << "download failed" << std::endl;
        return false;
    }
    return false;
}

void S3HttpClient::RegisterUploadProgress(std::function<void(int)> call_back)
{
    http_client_ptr_->RegisterUploadProgressCallback(call_back);
}

void S3HttpClient::RegisterDownLoadProgress(std::function<void(int)> call_back)
{
    http_client_ptr_->RegisterDownloadProgressCallback(call_back);
}

void S3HttpClient::Stop()
{
    http_client_ptr_->StopRequest();
}

void S3HttpClient::RsetStop()
{
    http_client_ptr_->RsetStop();
}

}