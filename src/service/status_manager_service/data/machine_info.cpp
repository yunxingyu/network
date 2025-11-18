#include "machine_info.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <file_utils.h>
#include "ld_log.h"
#include "platform_type.h"

namespace fs = std::filesystem;

namespace MachineInfo 
{

std::string dev_sn  {""};
std::string url_prefix  {""};

#if IOT_PLATFORM == AWS_IOT
ParamMonitor<std::string> aws_iot_host      {""};
ParamMonitor<int> aws_iot_port              {8883};
ParamMonitor<std::string> aws_cert_path     {""};  //aws_iot 证书路径
ParamMonitor<std::string> aws_key_path      {""};  //aws_iot 密钥路径
ParamMonitor<std::string> aws_ca_path       {""};  //aws_iot CA路径
#endif

void on_init()
{
    std::string machin_file = MACHIN_INFO_FILE;
    try {
        nlohmann::json root_json;
        std::ifstream jfile(machin_file.c_str());
        jfile >> root_json;
        jfile.close();
        LOGI("%s", root_json.dump().c_str());
        std::string str_dev_sn = root_json["sn"].get<std::string>();
        std::string str_url_prefix = root_json["url_prefix"].get<std::string>();
        dev_sn = str_dev_sn;
        url_prefix = str_url_prefix;
        LOGI("dev_sn:%s, url_prefix:%s", dev_sn.c_str(), url_prefix.c_str());

    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        std::string str_aws_iot_host = root_json["aws_iot_host"].get<std::string>();
        std::string str_aws_port = root_json["aws_iot_port"].get<std::string>();
        std::string str_aws_cert_path = root_json["aws_iot_cert_file"].get<std::string>();
        std::string str_aws_key_path = root_json["aws_iot_key_file"].get<std::string>();
        std::string str_aws_ca_path = root_json["aws_iot_ca_file"].get<std::string>();

        aws_iot_host.reset(str_aws_iot_host);
        aws_iot_port.reset(std::stoi(str_aws_port));
        aws_cert_path.reset(str_aws_cert_path);
        aws_key_path.reset(str_aws_key_path);
        aws_ca_path.reset(str_aws_ca_path);
    } else if (PlatformUtils::GetCurrentPlatformType() == PlatformType::IROBOT_IOT) {
        std::string str_aws_iot_host = root_json["aws_iot_host"].get<std::string>();
        aws_iot_host.reset(str_aws_iot_host);
    }
    } catch (nlohmann::json::parse_error &e) {
        std::cout << "parse aws param error: " << e.what() << std::endl;
    }
}

}