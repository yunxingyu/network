#pragma once
/**
 * @file aws_s3_platform.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 
 * @version 0.1
 * @date 2024-08-14
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include "cloud_storage_platform.h"
#include <memory>

#include "s3_http_client.h"
#include "s3_protocol_define.h"

namespace AwsS3
{

class AwsS3Platform : public CloudStoragePlatFormInf
{
public:
    AwsS3Platform(IotEnvironment* iot_env);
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
    virtual int UploadFile(const std::string& param) override;

    /**
     * @brief 下载文件接口
     * @param param 
     * @return int 
     */
    virtual int DownLoadFile(const std::string& param) override;

    /**
     * @brief 注册上传进度回调接口
     */
    virtual void RegisterUploadProgress(std::function<void(int)> call_back) override;

    /**
     * @brief 注册下载进度回调接口
     */
    virtual void RegisterDownLoadProgress(std::function<void(int)> call_back) override;

    /**
     * @brief 中断上传接口
     */
    virtual void Stop() override;
private:
    // 获取与连接参数
    bool get_sts_param(std::string & param, const S3Protocol::UploadFileRequest& upload_file_req);
    // 获取token
    std::string get_token(std::string &sn);
    // 解析sts参数
    bool parse_s3_param(const std::string& param, S3Param& s3_data);
private:
    std::shared_ptr<S3HttpClient> s3_http_client_ptr_   {nullptr};
};

class AwsS3Factory : public CloudStoragePlatFormFactory
{
public:
    AwsS3Factory(IotEnvironment* iot_env) : CloudStoragePlatFormFactory(iot_env) {}

    virtual ~AwsS3Factory() {}

    virtual std::shared_ptr<CloudStoragePlatFormInf> CreateObj()
    {
        std::shared_ptr<CloudStoragePlatFormInf> aws_s3 = std::make_shared<AwsS3Platform>(iot_env_ptr_);
        return aws_s3;
    }
};

}