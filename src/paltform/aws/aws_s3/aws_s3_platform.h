#pragma once

#include "iot_cloud_storage.h"

namespace AwsS3
{

class AwsS3Platform : public IotCloudStorageInf
{
public:
    AwsS3Platform(IotEnvironment* iot_env);
    virtual ~AwsS3Platform();

    virtual int OnInit() override;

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
    virtual void RegisterUploadProgress(std::function<void(int)>) override;

    /**
     * @brief 注册下载进度回调接口
     */
    virtual void RegisterDownLoadProgress(std::function<void(int)>) override;

    /**
     * @brief 中断上传接口
     */
    virtual void Stop() override;
};

class AwsS3Factory : public IotCloudStorageFactory
{
public:
    AwsS3Factory(IotEnvironment* iot_env) : IotCloudStorageFactory(iot_env) {}

    virtual ~AwsS3Factory() {}

    virtual std::shared_ptr<IotCloudStorageInf> CreateObj()
    {
        std::shared_ptr<IotCloudStorageInf> aws_s3 = std::make_shared<AwsS3Platform>(iot_env_ptr_);
        return aws_s3;
    }
};

}