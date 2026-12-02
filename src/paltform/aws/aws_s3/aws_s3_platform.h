#pragma once
/**
 * @file aws_s3_platform.h
 * @author {zhoukanghua} (zhoukanghua@ldrobot.com)
 * @brief 
 * @version 0.2
 * @date 2026-05-18
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include "model_cloud_storage.h"
#include <cstdint>
#include <memory>
#include <map>
#include <mutex>
#include <utility>
#include <string>

#include "s3_http_client.h"
#include "s3_sts_client.h"
#include "s3_protocol_define.h"
#include "record_file_manager.h"

namespace AwsS3 {

class AwsS3Platform : public ModelCloudStorage {
public:
    AwsS3Platform();
    virtual ~AwsS3Platform();

    /**
     * @brief
     * @return int
     */
    virtual int OnInit() override;

    /**
     * @brief
     * @param param
     * @param call_back 上传进度回调（百分比0~99），可为空
     * @return int
     */
    virtual int UploadFile(const std::string& param, const std::string& file_path, int timeout = 0, std::function<void(int)> call_back = std::function<void(int)>(), std::string *s3_key = nullptr) override;

     /**
     * @brief 上传文件接口
     * @param param 参数列表
     * @param data 上传数据
     * @param len 数据长度
     * @return int
     */
    virtual int UploadFile(const std::string& param, const char* data, long len, int timeout = 0);

    /**
     * @brief 下载文件接口
     * @param param
     * @return int
     */
    virtual int DownLoadFile(const std::string& param, int timeout = 0, std::function<void(int)> call_back = std::function<void(int)>()) override;

    /**
     * @brief 发送消息码到后台
     *
     * @param code_type
     * @param code
     */
    void SendDeviceCode(const std::string &code_type, int code);

    /**
     * @brief 获取环境变量
     *
     */
    bool RequestDevEnv();

    /**
     * @brief 结束当前传输任务
     */
    void StopCurrentTask();

    /**
     * @brief 接触传输限制
     */
    void ResetCurlTask();

    bool SendMowRecordData(const std::string& file_name);

private:
    // ========== 预链接方式 ==========
    // 获取与连接参数
    bool get_sts_param(std::string & param, const AwsS3::S3StsParam& upload_file_req);
    // 获取token
    std::string get_token(std::string &sn);
    // 解析sts参数
    bool parse_s3_param(const std::string& param, S3Param& s3_data);

    /**
     * @brief 获取上传预链接
     * @param s3_data
     * @param upload_file_req
     * @return true
     * @return false
     */
    bool RequestPostPresignUrl(S3Param &s3_data, const AwsS3::S3StsParam& upload_file_req);

    /**
     * @brief 获取下载欲链接
     * @param s3_data
     * @param download_file_req
     * @return true
     * @return false
     */
    bool RequestGetPresignUrl(S3Param &s3_data, const AwsS3::S3StsParam& download_file_req);

    /**
     * @brief 更新预链接参数
     *
     * @param key
     * @param param
     */
    void SetS3Param(const std::string& key, const S3Param& param);

    /**
     * @brief 获取欲链接对象
     *
     * @param key
     * @return S3Param
     */
    S3Param GetS3Param(const std::string& key) const;

    // ========== STS方式 ==========
    // STS临时凭证信息，从后端 /device/v2/role/arn 接口获取
    // 一个ArnInfo对应一组S3桶的临时访问凭证（device_arn_ 用于设备数据桶，log_arn_ 用于日志桶）
    struct ArnInfo {
        std::string access_key_id;      // AWS临时访问密钥ID
        std::string secret_access_key;  // AWS临时秘密访问密钥
        std::string session_token;      // AWS会话令牌（STS必需，与AK/SK配合使用）
        std::string region;             // AWS区域，如 "cn-north-1"
        std::string bucket;             // S3桶名称
        // 服务端返回的目录前缀映射，格式如: {"device": "MGS02/device/{sn}/", "image": "MGS02/image/{sn}/"}
        // 用于拼接S3对象key: key = dirs[type] + file_name
        std::map<std::string, std::string> dirs; // dir_type -> path prefix
        uint64_t expire_time = 0; // 凭证过期时间戳（秒）
    };

    /**
     * @brief STS方式上传文件（从本地文件路径）
     * @param param JSON序列化的S3Protocol::UploadFileRequest参数
     * @param file_path 本地文件完整路径
     * @param timeout 超时秒数，0为自动计算
     * @return 0成功 -1失败
     *
     * S3 key拼接: key = ResolveArnAndDir(category, sub_category)的dir_prefix + file_name
     * 签名方式: AWS Signature V4 (PUT请求)
     */
    int UploadFileBySts(const std::string& param, const std::string& file_path, int timeout, std::function<void(int)> call_back = std::function<void(int)>(), std::string *s3_key = nullptr);

    /**
     * @brief STS方式上传数据（从内存缓冲区）
     * @param param JSON序列化的S3Protocol::UploadFileRequest参数
     * @param data 数据指针
     * @param len 数据长度
     * @param timeout 超时秒数，0为自动计算
     * @return 0成功 -1失败
     *
     * 与UploadFileBySts区别: 数据从内存直接发送，不走文件IO
     * 签名时会计算实际payload的SHA256（非UNSIGNED-PAYLOAD）
     */
    int UploadDataBySts(const std::string& param, const char* data, long len, int timeout);

    /**
     * @brief STS方式下载文件到本地
     * @param param JSON序列化的S3Protocol::DownLoadFileRequest参数
     * @param timeout 超时秒数
     * @param call_back 进度回调函数
     * @return 0成功 -1失败
     *
     * 签名方式: AWS Signature V4 (GET请求, UNSIGNED-PAYLOAD)
     */
    int DownloadFileBySts(const std::string& param, int timeout, std::function<void(int)> call_back);

    /**
     * @brief 向后端请求STS临时凭证
     * @return true成功 false失败
     *
     * 调用后端接口 /device/v2/role/arn，获取 device_arn 和 log_arn 两组临时凭证
     */
    bool RequestStsArn();

    /**
     * @brief 解析后端返回的STS ARN JSON响应
     * @param response HTTP响应体JSON字符串
     * @return true解析成功 false解析失败
     */
    bool ParseStsArnResponse(const std::string& response);

    /**
     * @brief 按需刷新STS临时凭证
     * @return true凭证有效（已刷新或无需刷新） false刷新失败
     *
     * 检查逻辑: 当前时间距离arn_expire_time_是否超过阈值，超过则自动调用RequestStsArn刷新
     */
    bool RefreshStsArnIfNeeded();

    /**
     * @brief 根据category和sub_category解析对应的ARN凭证和目录前缀
     *
     * S3 key的拼接公式: key = dir_prefix + file_name
     * 此函数负责确定 dir_prefix 的值，由服务端STS ARN响应中的 dirs 映射提供。
     *
     * 路由规则:
     *   category="log"  + sub_category="picture" → 使用 device_arn_.dirs["image"]  (图片目录)
     *   category="log"  + 其他                   → 使用 log_arn_.dirs["device"]    (日志目录)
     *   category="record"                        → 使用 device_arn_.dirs["record"] (录制目录)
     *   category="device" (默认)                 → 使用 device_arn_.dirs["device"] (设备数据目录)
     *
     * 示例: category="device" 时, dir_prefix 类似 "MGS02/device/25462LGP00020038/"
     *       再拼接 file_name="data_point/data_point_collection.json"
     *       最终 key = "MGS02/device/25462LGP00020038/data_point/data_point_collection.json"
     *
     * @param category     分类，如 "device"、"log"、"record"
     * @param sub_category 子分类，如 "data_point"、"map"、"path"、"rtk"、"picture"
     * @return pair<ARN指针, 目录前缀字符串>
     */
    std::pair<const ArnInfo*, std::string> ResolveArnAndDir(const std::string& category, const std::string& sub_category);

    /**
     * @brief 获取或创建S3StsClient实例（每个ArnInfo对应一个client）
     * @param arn_info STS临时凭证信息
     * @return S3StsClient智能指针
     *
     * 实现: device_arn_ 对应 device_sts_client_, log_arn_ 对应 log_sts_client_
     * 首次获取时自动Init，凭证更新后自动重建
     */
    std::shared_ptr<S3StsClient> GetStsClient(const ArnInfo& arn_info);

private:
    std::shared_ptr<S3HttpClient> s3_http_client_ptr_   {nullptr};

    std::map<std::string, S3Param> s3_param_map_;   // 映射 文件传输类型 S3欲链接参数

    std::mutex mutex_;

    // STS相关
    std::shared_ptr<S3StsClient> device_sts_client_    {nullptr};
    std::shared_ptr<S3StsClient> log_sts_client_       {nullptr};
    ArnInfo device_arn_;
    ArnInfo log_arn_;
    uint64_t arn_expire_time_ = 0;
};

class AwsS3Factory : public CloudStorageFactory
{
public:
    AwsS3Factory() : CloudStorageFactory() {}

    virtual ~AwsS3Factory() {}

    virtual std::shared_ptr<ModelCloudStorage> CreateObj() {
        if (aws_s3_ == nullptr) {
            aws_s3_ = std::make_shared<AwsS3Platform>();
        }
        return aws_s3_;
    }
private:
    static std::shared_ptr<ModelCloudStorage> aws_s3_;
};

}