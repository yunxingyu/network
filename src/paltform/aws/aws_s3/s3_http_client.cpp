#include "s3_http_client.h"
#include <filesystem>
#include <iostream>
#include "ld_log.h"
#include "file_utils.h"

namespace fs = std::filesystem;

namespace AwsS3 {

S3HttpClient::S3HttpClient() {}

bool S3HttpClient::GetDownLoadStatus() {
    return http_client_.GetDownLoadStatus();
}

void S3HttpClient::CurlStop() {
    http_client_.CurlStop();
}

void S3HttpClient::CurlStart() {
    http_client_.CurlStart();
}

bool S3HttpClient::UploadFile(S3Param s3_data, const char* data, long len, std::string & response, int timeout, std::function<void(int)> call_back) {
    std::vector<std::string> headers;
    headers.push_back("User-Agent:");
    headers.push_back("Accept:*/*");
    headers.push_back("Accept-Encoding:gzip,deflate,br");
    headers.push_back("Connection:keep-alive");

    std::map<std::string, std::string> form_map;
    form_map["key"]                 = s3_data.key;
    form_map["policy"]              = s3_data.policy;
    form_map["x-amz-algorithm"]     = s3_data.algorithm;
    form_map["x-amz-credential"]    = s3_data.credential;
    form_map["x-amz-date"]          = s3_data.date;
    form_map["x-amz-signature"]     = s3_data.signature;

    // 计算超时时间，按文件大小以每秒最小10kb传输计算
    if (timeout <= 0) {
        timeout = len / 10;
    }
    LOGD("upload set timeout= %d, size= %ld", timeout, len);

    Net::HttpClient http_client;
    int ret = http_client.UploadFromData(s3_data.url, headers, data, len, form_map, response, timeout);

    if (ret == 0) {
        LOGD("upload success");
        return true;
    } else {
        LOGD("upload failed");
        return false;
    }
}

bool S3HttpClient::UploadFile(S3Param s3_data, const std::string& file_path, std::string & response, int timeout, std::function<void(int)> call_back)
{
    std::vector<std::string> headers;
    headers.push_back("User-Agent:");
    headers.push_back("Accept:*/*");
    headers.push_back("Accept-Encoding:gzip,deflate,br");
    headers.push_back("Connection:keep-alive");

    std::map<std::string, std::string> form_map;
    form_map["key"]                 = s3_data.key;
    form_map["policy"]              = s3_data.policy;
    form_map["x-amz-algorithm"]     = s3_data.algorithm;
    form_map["x-amz-credential"]    = s3_data.credential;
    form_map["x-amz-date"]          = s3_data.date;
    form_map["x-amz-signature"]     = s3_data.signature;

    // 计算超时时间，按文件大小以每秒最小10kb传输计算
    if (timeout <= 0) {
        try {
            fs::path p(file_path);
            timeout = fs::file_size(p) / (10 * 1024);
            if ((fs::file_size(p) > 0 && fs::file_size(p) < 10 * 1024) || (timeout > 0 && timeout < 10)) {
                timeout += 10;
            }
            LOGD("upload set timeout= %d, size= %ld", timeout, fs::file_size(p));
        } catch (fs::filesystem_error &e) {
            LOGE("get file size failed: %s", e.what());
        }
    }
    if (timeout <= 0) {
        LOGE("file_path[%s] size is 0, error", file_path.c_str());
        FileUtils::RemoveFile(file_path);
        return false;
    }
    LOGD("upload set timeout= %d", timeout);

    Net::HttpClient http_client;
    int ret = http_client.UploadFromFile(s3_data.url, headers, file_path, form_map, response, timeout);

    if (ret == 0) {
        LOGD("upload success");
        return true;
    } else {
        LOGE("upload failed");
        return false;
    }
}

int S3HttpClient::DownloadFile(const std::string & url, const std::string& file_path, int timeout, std::function<void(int)> call_back) {
    // TODO:下载任务采用全局单例模式，支持中断任务操作
    if (call_back) {
        http_client_.RegisterDownloadProgressCallback(call_back);
    }
    std::vector<std::string> headers;
    return http_client_.DownloadFile(url, headers, file_path, timeout);
}

}