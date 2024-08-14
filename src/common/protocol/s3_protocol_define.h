#pragma once
#include <nlohmann/json.hpp>

namespace S3Protocol {
    
struct UploadFileRequest {
    std::string category;       //s3文件服务 桶名称
    std::string sub_category;   //s3文件服务 子目录
    std::string file_name;      //s3文件服务 文件路径如 2024-08-24/test.log
    std::string file_path;      //上传文件路径
};
// 字段必填
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(UploadFileRequest, category, sub_category, file_name, file_path)

struct DownLoadFileRequest {
    std::string url;            //下载文件url
    std::string file_path;      //下载文件保存位置
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(DownLoadFileRequest, url, file_path)


}
