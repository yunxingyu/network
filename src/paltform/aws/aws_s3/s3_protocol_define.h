#pragma once
#include <nlohmann/json.hpp>

namespace S3Protocol {

// 认证模式: 0-预链接(默认), 1-STS
static constexpr int AUTH_MODE_PRESIGN_URL = 0;
static constexpr int AUTH_MODE_STS = 1;

struct UploadFileRequest {
    std::string category;       //s3文件服务 桶名称
    std::string sub_category;   //s3文件服务 子目录
    std::string file_name;      //s3文件服务 文件路径如 2024-08-24/test.log
    std::string file_type;      //s3文件类型 地图、路径、区域、割草记录、日志
    int auth_mode = AUTH_MODE_PRESIGN_URL; // 认证模式 0-预链接 1-STS
};

inline void to_json(nlohmann::json& j, const UploadFileRequest& req) {
    j = nlohmann::json{{"category", req.category}, {"sub_category", req.sub_category},
        {"file_name", req.file_name}, {"file_type", req.file_type}, {"auth_mode", req.auth_mode}};
}

inline void from_json(const nlohmann::json& j, UploadFileRequest& req) {
    j.at("category").get_to(req.category);
    j.at("sub_category").get_to(req.sub_category);
    j.at("file_name").get_to(req.file_name);
    j.at("file_type").get_to(req.file_type);
    if (j.contains("auth_mode")) {
        j.at("auth_mode").get_to(req.auth_mode);
    } else {
        req.auth_mode = AUTH_MODE_PRESIGN_URL;
    }
}

struct DownLoadFileRequest {
    std::string url;            //下载文件url
    std::string file_path;      //下载文件保存位置
    int is_silent;             // 欲连接下载 1-与连接下载
    std::string category;       //s3文件服务 桶名称
    std::string sub_category;   //s3文件服务 子目录
    std::string file_name;      //s3文件服务 文件路径如 2024-08-24/test.log
    int auth_mode = AUTH_MODE_PRESIGN_URL; // 认证模式 0-预链接 1-STS
};

inline void to_json(nlohmann::json& j, const DownLoadFileRequest& req) {
    j = nlohmann::json{{"url", req.url}, {"file_path", req.file_path}, {"is_silent", req.is_silent},
        {"category", req.category}, {"sub_category", req.sub_category}, {"file_name", req.file_name},
        {"auth_mode", req.auth_mode}};
}

inline void from_json(const nlohmann::json& j, DownLoadFileRequest& req) {
    j.at("url").get_to(req.url);
    j.at("file_path").get_to(req.file_path);
    j.at("is_silent").get_to(req.is_silent);
    j.at("category").get_to(req.category);
    j.at("sub_category").get_to(req.sub_category);
    j.at("file_name").get_to(req.file_name);
    if (j.contains("auth_mode")) {
        j.at("auth_mode").get_to(req.auth_mode);
    } else {
        req.auth_mode = AUTH_MODE_PRESIGN_URL;
    }
}

struct SendDeviceCode {
    std::string type;       // 消息类型 事件码 错误码
    int code;               // ID
};
// 字段必填
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SendDeviceCode, type, code)

#define S3_FILE_TYPE_MAP        "map"
#define S3_FILE_TYPE_MULTI_MAPS "multi_maps"
#define S3_FILE_TYPE_PATH       "path"
#define S3_FILE_TYPE_AREA       "area"
#define S3_FILE_TYPE_RID_AREA   "ridable_area"
#define S3_FILE_TYPE_RECORD     "record"
#define S3_FILE_TYPE_TXT_LOG    "txt_log"
#define S3_FILE_TYPE_DRC_LOG    "drc_log"
#define S3_FILE_TYPE_RTK_LOG    "rtk_log"
#define S3_FILE_TYPE_IMAGE_LOG  "image_log"
#define S3_FILE_TYPE_CORE_DUMP  "core_dump"
#define S3_FILE_TYPE_SYS_CORE   "sys_core"
#define S3_FILE_TYPE_DATA_POINT "data_point"
#define S3_FILE_TYPE_RTK        "rtk_star"

}
