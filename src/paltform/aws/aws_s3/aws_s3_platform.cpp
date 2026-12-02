#include "aws_s3_platform.h"
#include "dev_param_info.h"
#include "http_util.h"
#include "ld_log.h"
#include "date_time.h"
#include "log_data_defined.h"
#include "machine_info.h"
#include "nlohmann/json.hpp"
#include "s3_url_util.h"
#include <chrono>
#include <md5.h>
#include <filesystem>
#include <iostream>

#include <aws/crt/Api.h>

namespace fs = std::filesystem;

namespace AwsS3 {
    std::shared_ptr<ModelCloudStorage> AwsS3Factory::aws_s3_ = nullptr;

    AwsS3Platform::AwsS3Platform() : s3_http_client_ptr_(std::make_shared<S3HttpClient>()) {

        s3_param_map_[S3_FILE_TYPE_MAP]         = S3Param();
        s3_param_map_[S3_FILE_TYPE_MULTI_MAPS]  = S3Param();
        s3_param_map_[S3_FILE_TYPE_PATH]        = S3Param();
        s3_param_map_[S3_FILE_TYPE_AREA]        = S3Param();
        s3_param_map_[S3_FILE_TYPE_RECORD]      = S3Param();
        s3_param_map_[S3_FILE_TYPE_TXT_LOG]     = S3Param();
        s3_param_map_[S3_FILE_TYPE_DRC_LOG]     = S3Param();
        s3_param_map_[S3_FILE_TYPE_RTK_LOG]     = S3Param();
        s3_param_map_[S3_FILE_TYPE_IMAGE_LOG]   = S3Param();
        s3_param_map_[S3_FILE_TYPE_CORE_DUMP]   = S3Param();
        s3_param_map_[S3_FILE_TYPE_SYS_CORE]    = S3Param();
        s3_param_map_[S3_FILE_TYPE_RTK]         = S3Param();
    }

    AwsS3Platform::~AwsS3Platform() {
    }

    int AwsS3Platform::OnInit() {
        return 0;
    }

    void AwsS3Platform::SetS3Param(const std::string& key, const S3Param& param) {
        auto it = s3_param_map_.find(key);
        if (it != s3_param_map_.end()) {
            s3_param_map_[key] = param;
        }
    }
    
    S3Param AwsS3Platform::GetS3Param(const std::string& key) const {
        auto it = s3_param_map_.find(key);
        if (it != s3_param_map_.end()) {
            return it->second;
        } else {
            // 如果没有找到，返回一个默认的 S3Param 对象
            return S3Param();
        }
    }


    void AwsS3Platform::StopCurrentTask() {
        LOGW("current_download_status[%d]", s3_http_client_ptr_->GetDownLoadStatus());

        s3_http_client_ptr_->CurlStop();
        uint64_t timestamp = GetSystemTickMs();
        if (s3_http_client_ptr_->GetDownLoadStatus()) {
            while (s3_http_client_ptr_->GetDownLoadStatus() == true && (GetSystemTickMs() - timestamp < 10 * 1000)) {
                SleepMs(100);
            }
        }

        LOGW("current_download_status[%d]", s3_http_client_ptr_->GetDownLoadStatus());
    }

    void AwsS3Platform::ResetCurlTask() {
        s3_http_client_ptr_->CurlStart();
    }

    bool AwsS3Platform::RequestPostPresignUrl(S3Param &s3_data, const AwsS3::S3StsParam& stru_sts_param) {
        std::string category = stru_sts_param.category;
        std::string sub_category = stru_sts_param.sub_category;
        std::string file_name = stru_sts_param.file_name;

        if (s3_data.expiration_time != 0 && 
            (GetSystemTickSec() - s3_data.expiration_time < 60 * 60) && 
            s3_data.url != "" && 
            file_name == s3_data.filename) {
            LOGI("no need to update %s PresignUrl GetSystemTickSec:%lld,expirtion_time:%lld", sub_category.c_str(), GetSystemTickSec(), s3_data.expiration_time);
            return true;
        }

        Net::HttpClient client;
        std::string url_prefix = MachineInfo::url_prefix;

        std::string sn = MachineInfo::dev_sn;
        std::string verification_token = HttpUtil::get_ld_token(sn);

        nlohmann::json query_param = {{"filename", file_name}, {"sn", sn}, {"category", category}, {"sub_category", sub_category}, {"verification_token", verification_token}};
        LOGD("%s", query_param.dump().c_str());

        std::string presign_url = url_prefix + "device/v2/presigned_url";
        std::string str_s3_param;

        int ret = client.SendPostRequest(presign_url, {}, query_param.dump(), str_s3_param, 10, "");
        LOGD("SendPostRequest: ret[%d], presign_url[%s], sn[%s], param[%s]", ret, presign_url.c_str(), sn.c_str(), str_s3_param.c_str());

        if (ret != 0) {
            return false;
        }

        if (parse_s3_param(str_s3_param, s3_data) == false) {
            LOGE("parse_s3_param failed");
            return false;
        }

        s3_data.filename = stru_sts_param.file_name;
        s3_data.expiration_time = GetSystemTickSec();

        return true;
    }

    bool AwsS3Platform::RequestGetPresignUrl(S3Param &s3_data, const AwsS3::S3StsParam& stru_sts_param) {
        std::string category = stru_sts_param.category;
        std::string sub_category = stru_sts_param.sub_category;
        std::string file_name = stru_sts_param.file_name;

        if (s3_data.expiration_time != 0 && 
            (GetSystemTickSec() - s3_data.expiration_time < 60 * 60) && 
            s3_data.url != "" && 
            file_name == s3_data.filename) {
            LOGI("no need to update %s PresignUrl GetSystemTickSec:%lld,expirtion_time:%lld", sub_category.c_str(), GetSystemTickSec(), s3_data.expiration_time);
            return true;
        }

        Net::HttpClient client;
        std::string url_prefix = MachineInfo::url_prefix;
        std::string sn = MachineInfo::dev_sn;
        std::string verification_token = HttpUtil::get_ld_token(sn);

        std::string presign_url = url_prefix + "device/v2/presigned_url" + "?filename=" + file_name + "&sn=" + sn + "&category=" + category + "&sub_category=" + sub_category + "&verification_token=" + verification_token;
        std::string str_s3_param;

        int ret = client.SendGetRequest(presign_url, {}, str_s3_param, 20, "");
        LOGD("SendGetRequest: ret[%d], presign_url[%s], sn[%s], param[%s]", ret, presign_url.c_str(), sn.c_str(), str_s3_param.c_str());

        if (ret != 0) {
            return false;
        }

        if (parse_s3_param(str_s3_param, s3_data) == false) {
            LOGE("parse_s3_param failed");
            return false;
        }

        s3_data.filename = stru_sts_param.file_name;
        s3_data.expiration_time = GetSystemTickSec();

        return true;
    }

    int AwsS3Platform::UploadFile(const std::string &param, const std::string &file_path, int timeout, std::function<void(int)> call_back, std::string *s3_key) {
        LOGD("AwsS3Platform::UploadFile");
        S3Protocol::UploadFileRequest upload_file_req;
        try {
            nlohmann::json json_param = nlohmann::json::parse(param);
            upload_file_req = json_param;
        } catch (nlohmann::json::exception &e) {
            std::cout << "parse upload param" << e.what() << std::endl;
            return -1;
        }

        // STS方式
        if (upload_file_req.auth_mode == S3Protocol::AUTH_MODE_STS) {
            return UploadFileBySts(param, file_path, timeout, call_back, s3_key);
        }

        // 预链接方式（默认）
        // 仅在获取预链接时加锁，传输阶段支持多线程并发
        S3Param s3_data;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            AwsS3::S3StsParam stru_sts_param;
            stru_sts_param.category = upload_file_req.category;
            stru_sts_param.sub_category = upload_file_req.sub_category;
            stru_sts_param.file_name = upload_file_req.file_name;
            stru_sts_param.file_type = upload_file_req.file_type;

            s3_data = GetS3Param(stru_sts_param.file_type);
            if (RequestPostPresignUrl(s3_data, stru_sts_param) == false) {
                return -1;
            }
            SetS3Param(stru_sts_param.file_type, s3_data);
        }

        // 锁外执行 HTTP 传输，支持多任务并发
        std::string response;
        bool bRet = false;
        if (s3_http_client_ptr_) {
            bRet = s3_http_client_ptr_->UploadFile(s3_data, file_path, response, timeout);
        }
        return bRet ? 0 : -1;
    }

    int AwsS3Platform::UploadFile(const std::string &param, const char *data, long len, int timeout) {
        LOGD("AwsS3Platform::UploadFile");
        S3Protocol::UploadFileRequest upload_file_req;
        try {
            nlohmann::json json_param = nlohmann::json::parse(param);
            upload_file_req = json_param;
        } catch (nlohmann::json::exception &e) {
            std::cout << "parse upload param" << e.what() << std::endl;
            return -1;
        }

        // STS方式
        if (upload_file_req.auth_mode == S3Protocol::AUTH_MODE_STS) {
            return UploadDataBySts(param, data, len, timeout);
        }

        // 预链接方式（默认）
        S3Param s3_data;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            LOGD("get_sts_param");
            std::string str_s3_param;
            AwsS3::S3StsParam stru_sts_param;
            stru_sts_param.category = upload_file_req.category;
            stru_sts_param.sub_category = upload_file_req.sub_category;
            stru_sts_param.file_name = upload_file_req.file_name;

            if (get_sts_param(str_s3_param, stru_sts_param) == false) {
                LOGE("get_sts_param failed");
                return -1;
            }
            if (parse_s3_param(str_s3_param, s3_data) == false) {
                LOGE("parse_s3_param failed");
                return -1;
            }
        }

        std::string response;
        bool bRet = false;
        if (s3_http_client_ptr_) {
            bRet = s3_http_client_ptr_->UploadFile(s3_data, data, len, response, timeout);
        }

        return bRet ? 0 : -1;
    }

    int AwsS3Platform::DownLoadFile(const std::string &param, int timeout, std::function<void(int)> call_back) {
        S3Protocol::DownLoadFileRequest download_file_req;
        try {
            nlohmann::json json_param = nlohmann::json::parse(param);
            download_file_req = json_param;
        } catch (nlohmann::json::exception &e) {
            std::cout << "parse down param" << e.what() << std::endl;
            return -1;
        }

        // STS方式
        if ((download_file_req.auth_mode == S3Protocol::AUTH_MODE_STS)&&(download_file_req.is_silent == 1)) {
            return DownloadFileBySts(param, timeout, call_back);
        }

        // 预链接方式（默认）
        if (download_file_req.is_silent == 1) {
            std::lock_guard<std::mutex> lock(mutex_);
            AwsS3::S3StsParam stru_sts_param;
            stru_sts_param.category = download_file_req.category;
            stru_sts_param.sub_category = download_file_req.sub_category;
            stru_sts_param.file_name = download_file_req.file_name;

            S3Param s3_data;
            if (RequestGetPresignUrl(s3_data, stru_sts_param) == false) {
                return -1;
            }
            download_file_req.url = s3_data.data;
        }

        LOGD("download file %s, file %s", download_file_req.url.c_str(), download_file_req.file_path.c_str());
        if (s3_http_client_ptr_) {
            return s3_http_client_ptr_->DownloadFile(download_file_req.url, download_file_req.file_path, timeout, call_back);
        }

        return -1;
    }

    // 获取预链接
    bool AwsS3Platform::get_sts_param(std::string &param, const AwsS3::S3StsParam &upload_file_req) {
        Net::HttpClient client;
        std::string url_prefix = MachineInfo::url_prefix;

        std::string category = upload_file_req.category;
        std::string sub_category = upload_file_req.sub_category;
        std::string file_name = upload_file_req.file_name;

        std::string sn = MachineInfo::dev_sn;
        std::string verification_token = HttpUtil::get_ld_token(sn);

        nlohmann::json query_param = {{"filename", file_name}, {"sn", sn}, {"category", category}, {"sub_category", sub_category}, {"verification_token", verification_token}};
        LOGD("%s", query_param.dump().c_str());

        std::string presign_url = url_prefix + "device/v2/presigned_url";

        int ret = client.SendPostRequest(presign_url, {}, query_param.dump(), param, 10, "");
        LOGD("SendPostRequest: ret[%d], presign_url[%s], sn[%s], param[%s]", ret, presign_url.c_str(), sn.c_str(), param.c_str());

        return ret == 0;
    }

    // 获取token
    std::string AwsS3Platform::get_token(std::string &sn) {
        auto now = std::chrono::system_clock::now();
        auto now_time_t = std::chrono::system_clock::to_time_t(now);
        std::string time_stamp = std::to_string(now_time_t);
        std::string sn_time = sn + time_stamp;
        MD5 md5_in;
        char *pp = const_cast<char *>(sn_time.c_str());
        char *md5out = md5_in.digestString(pp);
        std::string token = md5out + time_stamp;
        return token;
    }

    // 解析sts参数
    bool AwsS3Platform::parse_s3_param(const std::string &param, S3Param &s3_data) {
        try {
            nlohmann::json json_param = nlohmann::json::parse(param);

            if (json_param.contains("code") && json_param["code"] != 0) {
                LOGD("parse_s3_param failed. param = [%s]", param.c_str());
                return false;
            }

            if (json_param.contains("data") == false) {
                LOGD("parse_s3_param failed param = [%s]", param.c_str());
                return false;
            }

            if (json_param["data"].contains("presigned_url")) {
                s3_data.data = json_param["data"]["presigned_url"].get<std::string>();
                return true;
            }

            if (json_param["data"].contains("fields") == false) {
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
        } catch (nlohmann::json::exception &e) {
            LOGD("parse s3 sts param param = [%s] parse_error:[%s]", param.c_str(), e.what());
            return false;
        }
        LOGD("parse_s3_param success ...... ");
        return true;
    }

    void AwsS3Platform::SendDeviceCode(const std::string &code_type, int code) {
        std::lock_guard<std::mutex> lock(mutex_);

        Net::HttpClient client;
        std::string url_prefix = MachineInfo::url_prefix;
        std::string sn = MachineInfo::dev_sn;
        std::string verification_token = HttpUtil::get_ld_token(sn);

        nlohmann::json query_param = {{"code", code}, {"sn", sn}, {"code_type", code_type}, {"verification_token", verification_token}};
        LOGD("%s", query_param.dump().c_str());

        std::string code_url = url_prefix + "device/v3/code";

        std::string response_param;
        // 消息发送超时时间调整为10秒
        int ret = client.SendPostRequest(code_url, {}, query_param.dump(), response_param, 10, "");
        LOGD("SendDeviceCode: ret[%d], code_url[%s], sn[%s], param[%s]", ret, code_url.c_str(), sn.c_str(), response_param.c_str());
    }

    bool AwsS3Platform::RequestDevEnv() {
        std::lock_guard<std::mutex> lock(mutex_);

        Net::HttpClient client;
        std::string url_prefix = LD_URL_PREFIX;
        std::string sn = MachineInfo::dev_sn;
        std::string verification_token = HttpUtil::get_ld_token(sn);

        nlohmann::json query_param = {{"sn", sn}, {"verification_token", verification_token}};
        LOGD("%s", query_param.dump().c_str());

        std::string env_url = url_prefix + "/device/v2/env";

        std::string response_param;
        int ret = client.SendPostRequest(env_url, {}, query_param.dump(), response_param, 30, "");
        LOGD("RequestDevEnv: ret[%d], env_url[%s], sn[%s], param[%s]", ret, env_url.c_str(), sn.c_str(), response_param.c_str());

        try {
            nlohmann::json json_param = nlohmann::json::parse(response_param);

            if (json_param.contains("code") && json_param["code"] != 0) {
                LOGD("parse_s3_param failed. param = [%s]", response_param.c_str());
                return false;
            }

            if (json_param.contains("data") == false || json_param["data"].contains("url") == false) {
                LOGD("parse_s3_param failed param = [%s]", response_param.c_str());
                return false;
            }

            std::string url = json_param["data"]["url"];

            std::ifstream jfile(MACHIN_INFO_FILE);
            if (!jfile.is_open()) {
                LOGE("Failed to open file: %s", MACHIN_INFO_FILE);
                return false;
            }

            nlohmann::json root_json;
            jfile >> root_json;
            jfile.close();

            LOGI("Original JSON: %s", root_json.dump().c_str());
            root_json["url_prefix"] = url;
            LOGI("Updated JSON: %s", root_json.dump().c_str());

            std::ofstream ofile(MACHIN_INFO_FILE);
            if (!ofile.is_open()) {
                LOGE("Failed to open file: %s", MACHIN_INFO_FILE);
                return false;
            }

            ofile << root_json.dump(4); // 4 是缩进空格数，用于格式化输出
            ofile.close();

            MachineInfo::url_prefix = url;

        } catch (nlohmann::json::exception &e) {
            LOGD("parse s3 sts param param = [%s] parse_error:[%s]", response_param.c_str(), e.what());
            return false;
        }

        LOGD("parse_s3_param success ...... ");
        return true;
    }

    bool AwsS3Platform::SendMowRecordData(const std::string& file_name) {
        if (FileUtils::FileDirExists(MOW_RECORD_FILE_TMP_DIR) == true) {
            FileUtils::RemoveDir(MOW_RECORD_FILE_TMP_DIR);
        }
        FileUtils::CreateDir(MOW_RECORD_FILE_TMP_DIR);
        std::string command = "cd " + std::string(MOW_RECORD_FILE_DIR) + " && tar -zxvf " + file_name + " -C " + std::string(MOW_RECORD_FILE_TMP_DIR);
        system(command.c_str());
        // TODO:从MOW_RECORD_FILE_TMP_DIR中找到record_data开头的的json文件，并读取文件内容到param中
        std::string param;
        std::vector<std::string> file_list;
        FileUtils::GetRegFileListWaitoutDots(MOW_RECORD_FILE_TMP_DIR, file_list);
        bool find_ok = false;
        for (auto it = file_list.begin(); it != file_list.end(); it++) {
            if (it->find("record_data") != std::string::npos) {
                std::string file_path = std::string(MOW_RECORD_FILE_TMP_DIR) + "/" + *it;
                if (FileUtils::ReadFileToStr(file_path.c_str(), param) == false) {
                    LOGE("ReadFileToStr failed, file:%s", file_path.c_str());
                } else {
                    find_ok = true;
                }
                break;
            }
        }

        if (FileUtils::FileDirExists(MOW_RECORD_FILE_TMP_DIR) == true) {
            FileUtils::RemoveDir(MOW_RECORD_FILE_TMP_DIR);
        }

        if (find_ok == false) {
            LOGE("find record_data failed");
            return false;
        }
        MowRecordData mow_record_data;

        try {
            LOGD("Parsing JSON param: %s", param.c_str());
            nlohmann::json json_param = nlohmann::json::parse(param);

            // 检查是否有嵌套的 mow_record_data 结构
            if (json_param.contains("mow_record_data")) {
                LOGD("Found nested mow_record_data structure");
                mow_record_data = json_param["mow_record_data"];
            } else {
                LOGD("No nested structure, parsing directly");
                // 如果没有嵌套结构，直接解析
                mow_record_data = json_param;
            }
            LOGD("Successfully parsed MowRecordData");
        } catch (nlohmann::json::parse_error &e) {
            LOGE("parse upload param failed: %s", e.what());
            return false;
        } catch (nlohmann::json::out_of_range &e) {
            LOGE("JSON key not found: %s", e.what());
            return false;
        } catch (std::exception &e) {
            LOGE("Unexpected error: %s", e.what());
            return false;
        }

        std::lock_guard<std::mutex> lock(mutex_);

        Net::HttpClient client;
        std::string url_prefix = MachineInfo::url_prefix;
        std::string sn = MachineInfo::dev_sn;
        std::string verification_token = HttpUtil::get_ld_token(sn);

        nlohmann::json query_param = {{"verification_token", verification_token}};
        query_param["mow_record_data"] = mow_record_data;
        LOGD("%s", query_param.dump().c_str());

        std::string record_url = url_prefix + "device/v3/record/upload";

        std::string response_param;
        int ret = client.SendPostRequest(record_url, {}, query_param.dump(), response_param, 30, "");
        LOGD("SendMowRecordData: ret[%d], record_url[%s], sn[%s], param[%s]", ret, record_url.c_str(), sn.c_str(), response_param.c_str());
        return ret == 0 ? true : false;
    }

    // ========== STS方式实现 ==========
    std::shared_ptr<S3StsClient> AwsS3Platform::GetStsClient(const ArnInfo& arn_info) {
        std::shared_ptr<S3StsClient>* client_ptr = nullptr;
        if (&arn_info == &device_arn_) {
            client_ptr = &device_sts_client_;
        } else if (&arn_info == &log_arn_) {
            client_ptr = &log_sts_client_;
        } else {
            LOGE("GetStsClient: unknown ARN");
            return nullptr;
        }

        if (*client_ptr) {
            return *client_ptr;
        }

        *client_ptr = std::make_shared<S3StsClient>();
        StsConfig config;
        config.access_key_id = arn_info.access_key_id;
        config.secret_access_key = arn_info.secret_access_key;
        config.session_token = arn_info.session_token;
        config.region = arn_info.region;
        config.bucket = arn_info.bucket;

        if (!(*client_ptr)->Init(config)) {
            LOGE("GetStsClient: init failed, bucket=%s", arn_info.bucket.c_str());
            client_ptr->reset();
            return nullptr;
        }
        LOGI("GetStsClient: created client for bucket=%s, region=%s",
             arn_info.bucket.c_str(), arn_info.region.c_str());
        return *client_ptr;
    }

    bool AwsS3Platform::RequestStsArn() {
        Net::HttpClient client;
        std::string url_prefix = MachineInfo::url_prefix;
        std::string sn = MachineInfo::dev_sn;
        std::string verification_token = HttpUtil::get_ld_token(sn);

        nlohmann::json query_param = {{"sn", sn}, {"verification_token", verification_token}};
        std::string url = url_prefix + "device/v2/role/arn";
        std::string response;

        int ret = client.SendPostRequest(url, {}, query_param.dump(), response, 10, "");
        LOGD("RequestStsArn: ret[%d], url[%s], response[%s]", ret, url.c_str(), response.c_str());

        if (ret != 0) {
            LOGE("RequestStsArn: HTTP request failed, ret=%d", ret);
            return false;
        }

        return ParseStsArnResponse(response);
    }

    bool AwsS3Platform::ParseStsArnResponse(const std::string& response) {
        try {
            nlohmann::json json_param = nlohmann::json::parse(response);

            if (json_param.contains("code") && json_param["code"] != 0) {
                LOGE("ParseStsArnResponse: server error, code=%d, response=%s",
                     json_param["code"].get<int>(), response.c_str());
                return false;
            }

            if (!json_param.contains("data")) {
                LOGE("ParseStsArnResponse: missing data field, response=%s", response.c_str());
                return false;
            }

            auto& data = json_param["data"];
            uint64_t now = GetSystemTickSec();

            auto parse_arn = [&](const std::string& key, ArnInfo& arn) -> bool {
                if (!data.contains(key)) {
                    LOGE("ParseStsArnResponse: missing %s", key.c_str());
                    return false;
                }
                auto& j = data[key];
                arn.access_key_id = j.value("access_key_id", "");
                arn.secret_access_key = j.value("secret_access_key", "");
                arn.session_token = j.value("session_token", "");
                arn.region = j.value("region_id", "");
                arn.bucket = j.value("bucket_name", "");
                // region 为空时使用 data 级别的 region_id
                if (arn.region.empty()) {
                    arn.region = data.value("region_id", "");
                }
                arn.dirs.clear();
                if (j.contains("dir") && j["dir"].is_object()) {
                    for (auto& [k, v] : j["dir"].items()) {
                        if (v.is_string()) {
                            arn.dirs[k] = v.get<std::string>();
                        }
                    }
                }
                if (arn.access_key_id.empty() || arn.secret_access_key.empty() || arn.bucket.empty()) {
                    LOGE("ParseStsArnResponse: %s missing required fields", key.c_str());
                    return false;
                }
                return true;
            };

            if (!parse_arn("device_arn", device_arn_)) return false;
            if (!parse_arn("log_arn", log_arn_)) return false;

            uint64_t duration = data.value("duration_seconds", 3600);
            arn_expire_time_ = now + duration;
            LOGI("ParseStsArnResponse: device_bucket=%s, log_bucket=%s, dirs_count=%zu/%zu, expire_at=%lu",
                 device_arn_.bucket.c_str(), log_arn_.bucket.c_str(),
                 device_arn_.dirs.size(), log_arn_.dirs.size(), arn_expire_time_);
            return true;
        } catch (nlohmann::json::parse_error& e) {
            LOGE("ParseStsArnResponse: JSON parse error: %s", e.what());
            return false;
        } catch (std::exception& e) {
            LOGE("ParseStsArnResponse: exception: %s", e.what());
            return false;
        }
    }

    bool AwsS3Platform::RefreshStsArnIfNeeded() {
        // 提前5分钟刷新
        if (arn_expire_time_ == 0 || GetSystemTickSec() + 300 >= arn_expire_time_) {
            LOGI("RefreshStsArnIfNeeded: STS ARN expired or not fetched, refreshing...");
            if (RequestStsArn()) {
                // 凭证已更新，清除旧client以使用新凭证
                device_sts_client_.reset();
                log_sts_client_.reset();
                return true;
            }
            return false;
        }
        return true;
    }

    std::pair<const AwsS3Platform::ArnInfo*, std::string> AwsS3Platform::ResolveArnAndDir(
        const std::string& category, const std::string& sub_category) {
        if (category == "log") {
            if (sub_category == "picture") {
                return {&device_arn_, device_arn_.dirs.count("image") ? device_arn_.dirs["image"] : ""};
            }
            return {&log_arn_, log_arn_.dirs.count("device") ? log_arn_.dirs["device"] : ""};
        }
        if (category == "record") {
            return {&device_arn_, device_arn_.dirs.count("record") ? device_arn_.dirs["record"] : ""};
        }
        if (category == "firmware") {
            std::string prefix = device_arn_.dirs.count("firmware") ? device_arn_.dirs["firmware"] : "firmware/";
            LOGI("ResolveArnAndDir: firmware using device_arn, bucket=%s, prefix=%s",
                 device_arn_.bucket.c_str(), prefix.c_str());
            return {&device_arn_, prefix};
        }
        return {&device_arn_, device_arn_.dirs.count("device") ? device_arn_.dirs["device"] : ""};
    }

    int AwsS3Platform::UploadFileBySts(const std::string& param, const std::string& file_path, int timeout, std::function<void(int)> call_back, std::string *s3_key) {
        S3Protocol::UploadFileRequest req;
        try {
            req = nlohmann::json::parse(param);
        } catch (nlohmann::json::parse_error &e) {
            LOGE("UploadFileBySts: parse param failed: %s", e.what());
            return -1;
        }

        std::string bucket;
        std::string key;
        std::shared_ptr<S3StsClient> client;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!RefreshStsArnIfNeeded()) {
                LOGE("UploadFileBySts: failed to refresh STS ARN");
                return -1;
            }

            auto arn_dir = ResolveArnAndDir(req.category, req.sub_category);
            const ArnInfo* arn_info = arn_dir.first;
            const std::string& dir_prefix = arn_dir.second;
            if (!arn_info || dir_prefix.empty()) {
                LOGE("UploadFileBySts: failed to resolve ARN for category=%s, sub_category=%s",
                     req.category.c_str(), req.sub_category.c_str());
                return -1;
            }

            client = GetStsClient(*arn_info);
            if (!client) {
                return -1;
            }

            bucket = arn_info->bucket;
            key = dir_prefix + req.file_name;
        }

        // 回填 "bucket_name/object_key"，供调用方上报
        if (s3_key) {
            *s3_key = bucket.empty() ? key : (bucket + "/" + key);
        }

        LOGI("UploadFileBySts: bucket=%s, key=%s, file=%s", bucket.c_str(), key.c_str(), file_path.c_str());
        return client->UploadFile(bucket, key, file_path, timeout, std::move(call_back));
    }

    int AwsS3Platform::UploadDataBySts(const std::string& param, const char* data, long len, int timeout) {
        S3Protocol::UploadFileRequest req;
        try {
            req = nlohmann::json::parse(param);
        } catch (nlohmann::json::parse_error &e) {
            LOGE("UploadDataBySts: parse param failed: %s", e.what());
            return -1;
        }

        std::string bucket;
        std::string key;
        std::shared_ptr<S3StsClient> client;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!RefreshStsArnIfNeeded()) {
                LOGE("UploadDataBySts: failed to refresh STS ARN");
                return -1;
            }

            auto arn_dir = ResolveArnAndDir(req.category, req.sub_category);
            const ArnInfo* arn_info = arn_dir.first;
            const std::string& dir_prefix = arn_dir.second;
            if (!arn_info || dir_prefix.empty()) {
                LOGE("UploadDataBySts: failed to resolve ARN for category=%s, sub_category=%s",
                     req.category.c_str(), req.sub_category.c_str());
                return -1;
            }

            client = GetStsClient(*arn_info);
            if (!client) {
                return -1;
            }

            bucket = arn_info->bucket;
            key = dir_prefix + req.file_name;
        }

        LOGI("UploadDataBySts: bucket=%s, key=%s, len=%ld", bucket.c_str(), key.c_str(), len);
        return client->UploadData(bucket, key, data, len, timeout);
    }

    int AwsS3Platform::DownloadFileBySts(const std::string& param, int timeout, std::function<void(int)> call_back) {
        S3Protocol::DownLoadFileRequest req;
        try {
            req = nlohmann::json::parse(param);
        } catch (nlohmann::json::parse_error &e) {
            LOGE("DownloadFileBySts: parse param failed: %s", e.what());
            return -1;
        }

        // presigned URL 已自带签名，直接 HTTP GET 下载，无需 STS 凭证重新签名；
        // 否则 STS 凭证 + key 拼接会拼出不存在的 S3 路径，导致 403
        // if (S3UrlUtil::IsPresignedS3Url(req.url)) {
        //     LOGI("DownloadFileBySts: presigned URL, direct download: %s", req.url.c_str());
        //     if (s3_http_client_ptr_) {
        //         return s3_http_client_ptr_->DownloadFile(req.url, req.file_path, timeout, call_back);
        //     }
        //     LOGE("DownloadFileBySts: s3_http_client_ptr_ is null");
        //     return -1;
        // }

        // file_name 缺失时，从 url 中提取 S3 对象 key（去掉 host、bucket 名、query string）
        // 注意：从 url 提取的已是完整 S3 key，后续不再拼接 dir_prefix，避免前缀重复（如 firmware/firmware/）
        std::string effective_file_name = req.file_name;
        bool key_from_url = false;
        if (effective_file_name.empty() && !req.url.empty()) {
            effective_file_name = S3UrlUtil::ExtractS3KeyFromUrl(req.url);
            key_from_url = true;
            LOGI("DownloadFileBySts: extracted file_name from url: %s", effective_file_name.c_str());
        }

        if (effective_file_name.empty()) {
            LOGE("DownloadFileBySts: file_name is empty and url has no valid path");
            return -1;
        }

        // category 为空时使用默认 device 桶
        std::string category = req.category.empty() ? std::string("device") : req.category;

        std::string bucket;
        std::string key;
        std::string file_path = req.file_path;
        std::shared_ptr<S3StsClient> client;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!RefreshStsArnIfNeeded()) {
                LOGE("DownloadFileBySts: failed to refresh STS ARN");
                return -1;
            }

            auto arn_dir = ResolveArnAndDir(category, req.sub_category);
            const ArnInfo* arn_info = arn_dir.first;
            const std::string& dir_prefix = arn_dir.second;
            if (!arn_info || dir_prefix.empty()) {
                LOGE("DownloadFileBySts: failed to resolve ARN for category=%s, sub_category=%s",
                     category.c_str(), req.sub_category.c_str());
                return -1;
            }

            client = GetStsClient(*arn_info);
            if (!client) {
                return -1;
            }

            bucket = arn_info->bucket;
            // url 提取的 key 已是完整路径（含目录前缀），无需再拼 dir_prefix；
            // 调用方通过 file_name 传入的则是相对路径，需拼接 dir_prefix
            key = key_from_url ? effective_file_name : (dir_prefix + effective_file_name);
        }

        LOGI("DownloadFileBySts: bucket=%s, key=%s, save=%s", bucket.c_str(), key.c_str(), file_path.c_str());
        return client->DownloadFile(bucket, key, file_path, timeout, call_back);
    }
}