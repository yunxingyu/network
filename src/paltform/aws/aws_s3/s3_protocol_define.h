#pragma once
#include <nlohmann/json.hpp>

namespace S3Protocol {
    
struct UploadFileRequest {
    std::string category;       //s3文件服务 桶名称
    std::string sub_category;   //s3文件服务 子目录
    std::string file_name;      //s3文件服务 文件路径如 2024-08-24/test.log
    std::string file_type;      //s3文件类型 地图、路径、区域、割草记录、日志
};
// 字段必填
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(UploadFileRequest, category, sub_category, file_name, file_type)

struct DownLoadFileRequest {
    std::string url;            //下载文件url
    std::string file_path;      //下载文件保存位置
    int is_silent;             // 欲连接下载 1-与连接下载 
    std::string category;       //s3文件服务 桶名称
    std::string sub_category;   //s3文件服务 子目录
    std::string file_name;      //s3文件服务 文件路径如 2024-08-24/test.log
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(DownLoadFileRequest, url, file_path, is_silent, category, sub_category, file_name)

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
