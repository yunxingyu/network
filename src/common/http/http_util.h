#pragma once

#include <chrono>
#include "md5.h"
#include <string>

#define LD_URL_PREFIX  "http://61.144.189.143:21489"

namespace HttpUtil
{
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
}

}