#include <iostream>
#include <memory>
#include <chrono>
#include <thread>
#include <nlohmann/json.hpp>
#include "md5.h"
#include "http_client.h"
extern "C" {
    #include <stdio.h>
    #include <unistd.h>
}

struct S3Param
{
    std::string key;
    std::string policy;
    std::string algorithm;
    std::string credential;
    std::string date;
    std::string signature;
};

struct S3Data
{
    std::string url;
    S3Param param;
};

std::string gen_token(std::string &sn) {
    auto now = std::chrono::system_clock::now();
    auto now_time_t = std::chrono::system_clock::to_time_t(now);
    std::string time_stamp = std::to_string(now_time_t);
    std::string sn_time = sn + time_stamp;
    MD5 md5_in;
    char *pp = const_cast<char*>(sn_time.c_str());
    char *md5out = md5_in.digestString(pp);
    std::string token = md5out + time_stamp;
    return token;
}

void gen_s3_headers(std::vector<std::string>& headers)
{
    headers.push_back("User-Agent:");
    headers.push_back("Accept:*/*");
    headers.push_back("Accept-Encoding:gzip,deflate,br");
    headers.push_back("Connection:keep-alive");
}

bool gen_s3_param(const std::string& param, S3Data& s3_data)
{
    try
    {
        nlohmann::json json_param = nlohmann::json::parse(param);
        
        std::string url = json_param["data"]["url"];
        nlohmann::json json_fields = json_param["data"]["fields"];

        s3_data.param.key               = json_param["data"]["fields"]["key"].get<std::string>();
        s3_data.param.policy            = json_param["data"]["fields"]["policy"].get<std::string>();
        s3_data.param.algorithm   = json_param["data"]["fields"]["x-amz-algorithm"].get<std::string>();
        s3_data.param.credential  = json_param["data"]["fields"]["x-amz-credential"].get<std::string>();
        s3_data.param.date        = json_param["data"]["fields"]["x-amz-date"].get<std::string>();
        s3_data.param.signature   = json_param["data"]["fields"]["x-amz-signature"].get<std::string>();
        s3_data.url = url;
    }
    catch(nlohmann::json::parse_error& e)
    {
        std::cerr << e.what() << '\n';
        return false;
    }
    return true;
}

/**
 * @brief 请求绑定设备测试
 */
void TEST_BIND_SERVER()
{
    Net::HttpClient client;
    std::string url_prefix = "http://61.144.189.143:21489";
    int user_id = 231;
    std::string sn = "24217HGE001A0020";
    std::string verification_token = gen_token(sn);

    nlohmann::json query_param = {{"user_id", user_id}, {"sn", sn}, {"verification_token", verification_token}};
    std::cout << query_param.dump() << std::endl;

    std::string bind_url = url_prefix + "/api/dev/device/bind";
    std::string response;
    int ret = client.SendPostRequest(bind_url, {}, query_param.dump(), response, 30, "");
    if(ret == 0){
        std::cout << response << std::endl;
    }else {
        std::cout << "error" << std::endl;
    }
}

/**
 * @brief 获取预连接测试
 * @param param 
 * @param file_name 
 * @return true 
 * @return false 
 */
bool TEST_GET_STS(std::string & param, const std::string& file_name)
{   
    Net::HttpClient client;
    std::string url_prefix = "http://61.144.189.143:21489";

    std::string category = "device";
    std::string sub_category = "log";

    std::string sn = "24217HGE001A0020";
    std::string verification_token      = gen_token(sn);

    nlohmann::json query_param = {{"filename", file_name}, {"sn", sn}, {"category", category}, {"sub_category", sub_category}, {"verification_token", verification_token}};
    std::cout << query_param.dump() << std::endl;

    std::string bind_url = url_prefix + "/api/dev/device/v2/presigned_url";
    int ret = client.SendPostRequest(bind_url, {}, query_param.dump(), param, 30, "");
    if(ret == 0){
        std::cout << param << std::endl;
    }else {
        std::cout << "error" << std::endl;
        return false;
    }

    return true;
}

/**
 * @brief 文件上传测试
 * @param param 
 * @param s3_data 
 * @param file_path 
 * @return true 
 * @return false 
 */
bool TEST_UPLOAD_LOG(std::string & param, S3Data s3_data, const std::string& file_path)
{
    Net::HttpClient client;

    std::vector<std::string> headers;
    headers.push_back("User-Agent:");
    headers.push_back("Accept:*/*");
    headers.push_back("Accept-Encoding:gzip,deflate,br");
    headers.push_back("Connection:keep-alive");

    std::map<std::string, std::string> form_map;
    form_map["key"] = s3_data.param.key;
    form_map["policy"] = s3_data.param.policy;
    form_map["x-amz-algorithm"] = s3_data.param.algorithm;
    form_map["x-amz-credential"] = s3_data.param.credential;
    form_map["x-amz-date"] = s3_data.param.date;
    form_map["x-amz-signature"] = s3_data.param.signature;

    int ret = client.UploadFromFile(s3_data.url, headers, file_path, form_map, param, "");
    if(ret == 0){
        std::cout << param << std::endl;
    }else {
        std::cout << "error" << std::endl;
        return false;
    }

    return true;
}

bool TEST_UPLOAD_LOG_DATA(std::string & param, S3Data s3_data, const char* data, long len)
{
    Net::HttpClient client;

    std::vector<std::string> headers;
    headers.push_back("User-Agent:");
    headers.push_back("Accept:*/*");
    headers.push_back("Accept-Encoding:gzip,deflate,br");
    headers.push_back("Connection:keep-alive");

    std::map<std::string, std::string> form_map;
    form_map["key"] = s3_data.param.key;
    form_map["policy"] = s3_data.param.policy;
    form_map["x-amz-algorithm"] = s3_data.param.algorithm;
    form_map["x-amz-credential"] = s3_data.param.credential;
    form_map["x-amz-date"] = s3_data.param.date;
    form_map["x-amz-signature"] = s3_data.param.signature;

    int ret = client.UploadFromData(s3_data.url, headers, data, len, form_map, param, "");
    if(ret == 0){
        std::cout << param << std::endl;
    }else {
        std::cout << "error" << std::endl;
        return false;
    }

    return true;
}

/**
 * @brief 文件上传中断测试
 * @param param 
 * @param s3_data 
 * @param file_path 
 */
void TEST_UPLOAD_LOG_INTERVAL(std::string & param, S3Data s3_data, const std::string& file_path)
{

    bool is_upload_finished = false;
    Net::HttpClient client;
    std::thread([&](){
        
        std::cout << "======start upload log" << std::endl;
        std::vector<std::string> headers;
        headers.push_back("User-Agent:");
        headers.push_back("Accept:*/*");
        headers.push_back("Accept-Encoding:gzip,deflate,br");
        headers.push_back("Connection:keep-alive");

        std::map<std::string, std::string> form_map;
        form_map["key"] = s3_data.param.key;
        form_map["policy"] = s3_data.param.policy;
        form_map["x-amz-algorithm"] = s3_data.param.algorithm;
        form_map["x-amz-credential"] = s3_data.param.credential;
        form_map["x-amz-date"] = s3_data.param.date;
        form_map["x-amz-signature"] = s3_data.param.signature;

        int ret = client.UploadFromFile(s3_data.url, headers, file_path, form_map, param, "");
        if(ret == 0){
            std::cout << "upload log success" << std::endl;
        }else {
            std::cout << "upload log failed" << std::endl;
        }

        is_upload_finished = true;
    }).detach();

    int i =1;
    while(!is_upload_finished){
        i++;
        if(i == 30){
            std::cout << "======stop upload log" << std::endl;
            client.StopRequest();
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    return;
}



int main()
{
    // TEST_BIND_SERVER();
    // std::string file_path = "/oem/mowpack/bin/test.log";
    // if(access(file_path.c_str(), F_OK | R_OK) != 0){
    //     std::cout << "file not exist or no read permission: " << file_path << std::endl;
    //     return -1;
    // }

    // std::string sts_param;
    // std::string file_name = "test12.log";
    // bool bRet = TEST_GET_STS(sts_param, file_name);

    // if(!bRet){
    //     std::cout << "get sts failed" << std::endl;
    //     return 0;
    // }

    // S3Data s3_data;
    // if(!gen_s3_param(sts_param, s3_data)){
    //     std::cout << "gen s3 param failed" << std::endl;
    //     return 0;
    // }

    // std::string response;
    // bRet = TEST_UPLOAD_LOG(response, s3_data, file_path);
    // if (!bRet)
    // {
    //     std::cout << "upload log failed" << std::endl;
    // }else{
    //     std::cout << "upload log success" << std::endl;
    // }

    // std::string response;
    // std::string upload_data = "test data";
    // long len  = upload_data.length();
    // bRet = TEST_UPLOAD_LOG_DATA(response, s3_data, upload_data.c_str(), len);
    // if (!bRet)
    // {
    //     std::cout << "upload log failed" << std::endl;
    // }else{
    //     std::cout << "upload log success" << std::endl;
    // }

    // std::string response;
    // TEST_UPLOAD_LOG_INTERVAL(response, s3_data, file_path);
    
    // for (int i = 0; i < 3; i++)
    // {
    // std::cout << "======stop upload log" << std::endl;
    // std::this_thread::sleep_for(std::chrono::seconds(1));
    // }

    // TEST_BIND_SERVER();

    auto  http_client_ptr_ = std::make_shared<Net::HttpClient>();
    std::string url = "https://s3.us-east-1.amazonaws.com/mower-us/voicePack/girl_zh?X-Amz-Algorithm=AWS4-HMAC-SHA256&X-Amz-Credential=AKIAV2C4RVIAKWZIS57Z%2F20240903%2Fus-east-1%2Fs3%2Faws4_request&X-Amz-Date=20240903T112801Z&X-Amz-Expires=5400&X-Amz-SignedHeaders=host&X-Amz-Signature=e92ecab89d42642167a8f33bb210203b8fe5ed3ba3c18f4d0362e483a37b8481";
    std::vector<std::string> headers;
    std::string file_path = "/oem/mowpack/bin/test.log";
    http_client_ptr_->DownloadFile(url, headers, file_path, "");

    for(int i = 0; i < 100; i++){
        std::cout << "======start download log" << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    return 0;
}