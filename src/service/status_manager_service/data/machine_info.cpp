#include "machine_info.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <file_utils.h>
#include "ld_log.h"
#include "platform_type.h"
#include "dev_model_status.h"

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
        DevModelStatus::url_prefix_current = url_prefix;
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

bool UpdateUrlPrefix(const std::string& new_url) {
    // 白名单
    const std::vector<std::string> allowed_urls = {
        "http://61.144.189.143:21489/api/dev/",
        "https://api.anthbot.com/api/v1/"
    };

    // 检查是否在白名单中
    bool valid = false;
    for (const auto& allowed : allowed_urls) {
        if (new_url == allowed) {
            valid = true;
            break;
        }
    }
    if (!valid) {
        LOGE("Invalid url_prefix: %s, not in allowed list", new_url.c_str());
        return false;
    }

    // 如果与当前 url_prefix 相同，不做任何操作
    if (url_prefix == new_url) {
        LOGI("url_prefix already set to %s, no change needed", new_url.c_str());
        return true;
    }

    // 执行更新（带重试和验证）
    const int max_retries = 3;
    const int retry_delay_ms = 100;

    try {
        // 1. 读取现有 JSON，准备新内容
        nlohmann::json root_json;
        std::ifstream jfile(MACHIN_INFO_FILE);
        if (!jfile.is_open()) {
            LOGE("Failed to open file for reading: %s", MACHIN_INFO_FILE);
            return false;
        }
        jfile >> root_json;
        jfile.close();

        root_json["url_prefix"] = new_url;
        std::string new_content = root_json.dump(4);

        // 2. 循环重试写入
        for (int attempt = 0; attempt < max_retries; ++attempt) {
            // 写入文件
            std::ofstream ofile(MACHIN_INFO_FILE);
            if (!ofile.is_open()) {
                LOGE("Failed to open file for writing (attempt %d/%d): %s",
                     attempt + 1, max_retries, MACHIN_INFO_FILE);
                if (attempt < max_retries - 1) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(retry_delay_ms));
                    continue;
                }
                return false;
            }

            ofile << new_content;
            ofile.flush();
            if (!ofile.good()) {
                LOGE("Write failed (stream bad) on attempt %d/%d", attempt + 1, max_retries);
                ofile.close();
                if (attempt < max_retries - 1) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(retry_delay_ms));
                    continue;
                }
                return false;
            }
            ofile.close();

            // 3. 验证写入内容
            std::ifstream verify_file(MACHIN_INFO_FILE);
            if (!verify_file.is_open()) {
                LOGE("Failed to open file for verification (attempt %d/%d)", attempt + 1, max_retries);
                if (attempt < max_retries - 1) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(retry_delay_ms));
                    continue;
                }
                return false;
            }

            nlohmann::json verify_json;
            try {
                verify_file >> verify_json;
            } catch (const nlohmann::json::parse_error& e) {
                LOGE("JSON parse error during verification: %s", e.what());
                verify_file.close();
                if (attempt < max_retries - 1) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(retry_delay_ms));
                    continue;
                }
                return false;
            }
            verify_file.close();

            // 比较 url_prefix 字段
            if (verify_json.contains("url_prefix") && verify_json["url_prefix"].is_string()) {
                std::string read_url = verify_json["url_prefix"].get<std::string>();
                if (read_url == new_url) {
                    // 验证成功，更新内存中的全局变量
                    url_prefix = new_url;
                    DevModelStatus::url_prefix_current = url_prefix;
                    LOGI("Successfully updated and verified url_prefix to %s", new_url.c_str());
                    return true;
                } else {
                    LOGE("Verification mismatch: expected '%s', got '%s'", new_url.c_str(), read_url.c_str());
                }
            } else {
                LOGE("Verification failed: 'url_prefix' field missing or not string");
            }

            if (attempt < max_retries - 1) {
                LOGW("Retrying write (attempt %d/%d)", attempt + 2, max_retries);
                std::this_thread::sleep_for(std::chrono::milliseconds(retry_delay_ms));
            }
        }

        LOGE("Failed to update url_prefix after %d attempts", max_retries);
        return false;

    } catch (const std::exception& e) {
        LOGE("Exception while updating url_prefix: %s", e.what());
        return false;
    }
}

}