#include "aws_s3_platform.h"

#include <chrono>
#include <md5.h>
#include "nlohmann/json.hpp"
#include "dev_param_info.h"
#include "machine_info.h"
#include "http_util.h"
#include "ld_log.h"

// #define URL_PREFIX  "http://61.144.189.143:21489"

namespace AwsS3
{

AwsS3Platform::AwsS3Platform()
{
    s3_http_client_ptr_ = std::make_shared<S3HttpClient>();
}

AwsS3Platform::~AwsS3Platform()
{
}

int AwsS3Platform::OnInit()
{
    return 0;
}

int AwsS3Platform::UploadFile(const std::string& param, const std::string& file_path, int timeout)
{
    LOGD("AwsS3Platform::UploadFile");
    if(s3_http_client_ptr_){
        s3_http_client_ptr_->RsetStop();
    }
    S3Protocol::UploadFileRequest upload_file_req;
    try
    {
        nlohmann::json json_param = nlohmann::json::parse(param);
        upload_file_req = json_param;
    }
    catch(nlohmann::json::parse_error& e)
    {
        std::cout << "parse upload param" << e.what() << std::endl;
        return -1;
    }

    //获取预连接参数
    LOGD("get_sts_param");
    std::string str_s3_param;

    AwsS3::S3StsParam stru_sts_param;
    stru_sts_param.category     = upload_file_req.category;
    stru_sts_param.sub_category = upload_file_req.sub_category;
    stru_sts_param.file_name    = upload_file_req.file_name;

    if(get_sts_param(str_s3_param, stru_sts_param) == false)
    {
        std::cout << "get_sts_param failed" << std::endl;
        return -1;
    }

    S3Param s3_data;
    if(parse_s3_param(str_s3_param, s3_data) == false)
    {
        std::cout << "parse_s3_param failed" << std::endl;
        return -1;
    }
    
    //上传文件
    std::string response;
    bool bRet = false;
    if(s3_http_client_ptr_){
        bRet = s3_http_client_ptr_->UploadFile(s3_data, file_path, response, timeout);
    }

    return bRet? 0 : -1;
}

int AwsS3Platform::UploadFile(const std::string& param, const char* data, long len, int timeout)
{
    LOGD("AwsS3Platform::UploadFile");
    if(s3_http_client_ptr_){
        s3_http_client_ptr_->RsetStop();
    }
    S3Protocol::UploadFileRequest upload_file_req;
    try
    {
        nlohmann::json json_param = nlohmann::json::parse(param);
        upload_file_req = json_param;
    }
    catch(nlohmann::json::parse_error& e)
    {
        std::cout << "parse upload param" << e.what() << std::endl;
        return -1;
    }

    //获取预连接参数
    LOGD("get_sts_param");
    std::string str_s3_param;

    AwsS3::S3StsParam stru_sts_param;
    stru_sts_param.category     = upload_file_req.category;
    stru_sts_param.sub_category = upload_file_req.sub_category;
    stru_sts_param.file_name    = upload_file_req.file_name;

    if(get_sts_param(str_s3_param, stru_sts_param) == false)
    {
        std::cout << "get_sts_param failed" << std::endl;
        return -1;
    }

    S3Param s3_data;
    if(parse_s3_param(str_s3_param, s3_data) == false)
    {
        std::cout << "parse_s3_param failed" << std::endl;
        return -1;
    }
    
    //上传文件
    std::string response;
    bool bRet = false;
    if(s3_http_client_ptr_){
        bRet = s3_http_client_ptr_->UploadFile(s3_data, data, len, response, timeout);
    }

    return bRet? 0 : -1;
}

int AwsS3Platform::DownLoadFile(const std::string& param, int timeout)
{
    S3Protocol::DownLoadFileRequest download_file_req;
    if(s3_http_client_ptr_){
        s3_http_client_ptr_->RsetStop();
    }
    try
    {
        nlohmann::json json_param = nlohmann::json::parse(param);
        download_file_req = json_param;
    }
    catch(nlohmann::json::parse_error& e)
    {
       std::cout << "parse down param" << e.what() << std::endl;
        return -1;
    }

    //获取与连接
    if(download_file_req.is_silent == 1){
        //获取预连接参数
        LOGD("DownLoadFile get_sts_param");
        std::string str_s3_param;

        AwsS3::S3StsParam stru_sts_param;
        stru_sts_param.category     = download_file_req.category;
        stru_sts_param.sub_category = download_file_req.sub_category;
        stru_sts_param.file_name    = download_file_req.file_name;

        if(get_sts_param(str_s3_param, stru_sts_param) == false)
        {
            std::cout << "get_sts_param failed" << std::endl; 
            LOGD("DownLoadFile get_sts_param failed. str_s3_param = [%s]",str_s3_param.c_str());
            return -1;
        }

        S3Param s3_data;
        if(parse_s3_param(str_s3_param, s3_data) == false)
        {
            std::cout << "parse_s3_param failed" << std::endl;
            LOGD("DownLoadFile parse_s3_param failed. str_s3_param = [%s]",str_s3_param.c_str());
            return -1;
        }

        download_file_req.url = s3_data.url;
    }

    //下载文件
    LOGD("download file %s, file %s", download_file_req.url.c_str(), download_file_req.file_path.c_str());
    std::string response;

    bool bRet = false;
    if(s3_http_client_ptr_){
        bRet = s3_http_client_ptr_->DownloadFile(download_file_req.url, download_file_req.file_path, timeout);
    }

    return bRet? 0 : -1;
}

void AwsS3Platform::RegisterUploadProgress(std::function<void(int)> call_back)
{
    if(s3_http_client_ptr_){
        s3_http_client_ptr_->RegisterUploadProgress(call_back);
    }
}

void AwsS3Platform::RegisterDownLoadProgress(std::function<void(int)> call_back)
{
    if(s3_http_client_ptr_){
        s3_http_client_ptr_->RegisterDownLoadProgress(call_back);
    }
}

void AwsS3Platform::Stop()
{
    if(s3_http_client_ptr_){
        s3_http_client_ptr_->Stop();
    }
}

// 获取与连接参数
bool AwsS3Platform::get_sts_param(std::string & param, const AwsS3::S3StsParam& upload_file_req)
{
    Net::HttpClient client;
    std::string url_prefix = LD_URL_PREFIX;

    std::string category = upload_file_req.category;
    std::string sub_category = upload_file_req.sub_category;
    std::string file_name = upload_file_req.file_name;

    std::string sn = MachineInfo::dev_sn;
    std::string verification_token = HttpUtil::get_ld_token(sn);

    nlohmann::json query_param = {{"filename", file_name}, {"sn", sn}, {"category", category}, {"sub_category", sub_category}, {"verification_token", verification_token}};
    std::cout << query_param.dump() << std::endl;

    // std::string bind_url = url_prefix + "/api/dev/device/v2/presigned_url";
    //std::string bind_url = url_prefix + "device/v2/presigned_url";
    std::string bind_url = url_prefix + "/api/dev/device/v2/presigned_url";
    int ret = client.SendPostRequest(bind_url, {}, query_param.dump(), param, 10, "");
    LOGD("SendPostRequest ret = %d param = [%s] bind_url = [%s] sn = [%s]",ret, param.c_str(), bind_url.c_str(), sn.c_str());
    if(ret == 0){
        std::cout << param << std::endl;
    }else {
        std::cout << "error" << std::endl;
        return false;
    }

    return true;
}

// 获取token
std::string AwsS3Platform::get_token(std::string &sn)
{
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

// 解析sts参数
bool AwsS3Platform::parse_s3_param(const std::string& param, S3Param& s3_data)
{
    try
    {
        nlohmann::json json_param = nlohmann::json::parse(param);

        if(json_param.contains("code") && json_param["code"] != 0){
            std::cout << "parse_s3_param failed" << std::endl;
            LOGD("parse_s3_param failed. param = [%s]", param.c_str());
            return false;
        } 

        if(json_param.contains("data") == false || json_param["data"].contains("fields") == false)
        {
            std::cout << "parse_s3_param failed" << std::endl;
            LOGD("parse_s3_param failed param = [%s]", param.c_str());
            return false;
        }
        
        nlohmann::json json_fields = json_param["data"]["fields"];

        s3_data.key         = json_param["data"]["fields"]["key"].get<std::string>();
        s3_data.policy      = json_param["data"]["fields"]["policy"].get<std::string>();
        s3_data.algorithm   = json_param["data"]["fields"]["x-amz-algorithm"].get<std::string>();
        s3_data.credential  = json_param["data"]["fields"]["x-amz-credential"].get<std::string>();
        s3_data.date        = json_param["data"]["fields"]["x-amz-date"].get<std::string>();
        s3_data.signature   = json_param["data"]["fields"]["x-amz-signature"].get<std::string>();
        s3_data.url         = json_param["data"]["url"];
    }
    catch(nlohmann::json::parse_error& e)
    {
        LOGD("parse s3 sts param param = [%s] parse_error:[%s]", param.c_str(), e.what());
        std::cout << "parse s3 sts param" << e.what() << std::endl;
        return false;
    }
    LOGD("parse_s3_param success ...... ");
    return true;
}

}