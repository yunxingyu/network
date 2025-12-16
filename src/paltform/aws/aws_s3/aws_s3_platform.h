#pragma once
/**
 * @file aws_s3_platform.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 
 * @version 0.1
 * @date 2024-08-14
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include "model_cloud_storage.h"
#include <memory>
#include <map>
#include <mutex>

#include "s3_http_client.h"
#include "s3_protocol_define.h"
#include "record_file_manager.h"

namespace AwsS3
{

class AwsS3Platform : public ModelCloudStorage
{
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
     * @return int 
     */
    virtual int UploadFile(const std::string& param, const std::string& file_path, int timeout = 0) override;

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

    /**
     * @brief 判断文件类型
     * @param key 
     */
    void UpdateType(const std::string& key);

    /**
     * @brief 解析mow记录数据
     * @param file_name 
     * @param mow_record_data 
     * @return true 
     * @return false 
     */
    bool ParseMowRecordData(const std::string& file_name, MowRecordData& mow_record_data);

private:
    std::shared_ptr<S3HttpClient> s3_http_client_ptr_   {nullptr};

    std::map<std::string, S3Param> s3_param_map_;   // 映射 文件传输类型 S3欲链接参数

    std::mutex mutex_;

    std::atomic<bool> is_log_   {false};   // 在上传日志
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