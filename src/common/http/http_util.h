#pragma once

#include <chrono>
#include <string>
#include "http_client.h"
#include "file_utils.h"
#include "md5.h"
#include "machine_info.h"

// #define LD_URL_PREFIX  "http://61.144.189.143:21489"        // 测试环境域名
#define LD_URL_PREFIX "https://api.anthbot.com/api/v1/"     // 生产环境域名

class HttpUtil
{
public:
// 获取token
static std::string get_ld_token(const std::string &sn)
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
};

// 恢复出厂设置，发送请求
static int SendClearServer(std::string cert_file)
{
    Net::HttpClient client;
    std::string url_prefix = LD_URL_PREFIX;

    //添加header
    char header[64] = {0};
    char cert_str[2048] = {0};
    int cert_len = FileUtils::GetFileSize(cert_file);
    FileUtils::ReadBinaryFile(cert_file.c_str(), cert_str, cert_len);
    char send_cert_factory_reset[33] = "";
    memcpy(send_cert_factory_reset, cert_str + 31, 32);
    snprintf(header, sizeof(header), "Authorization:%s", send_cert_factory_reset);

    std::vector<std::string> headers;
    headers.push_back(header);

    std::string sn = MachineInfo::dev_sn;
    std::string verification_token = HttpUtil::get_ld_token(sn);

    nlohmann::json query_param = {{"sn", sn}};

    // std::string bind_url = url_prefix + "/api/dev/device/v2/device/restore";
    std::string bind_url = url_prefix + "device/v2/device/restore";
    std::string response;
    int ret = client.SendPostRequest(bind_url, headers, query_param.dump(), response, 10, "");
    if(ret == 0){
        std::cout << response << std::endl;
    }else {
        std::cout << "HttpClient: send clear server data error" << std::endl;
        return ret;
    }
    return 0;
}

};