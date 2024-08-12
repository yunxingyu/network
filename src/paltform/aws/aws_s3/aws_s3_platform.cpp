#include "aws_s3_platform.h"

namespace AwsS3
{
AwsS3Platform::AwsS3Platform(IotEnvironment* iot_env) : IotCloudStorageInf(iot_env)
{
}

AwsS3Platform::~AwsS3Platform()
{
}

int AwsS3Platform::OnInit()
{
    return 0;
}

int AwsS3Platform::UploadFile(const std::string& param)
{
    return -1;
}

int AwsS3Platform::DownLoadFile(const std::string& param)
{
    return -1;
}

void AwsS3Platform::RegisterUploadProgress(std::function<void(int)>)
{

}

void AwsS3Platform::RegisterDownLoadProgress(std::function<void(int)>)
{

}

void AwsS3Platform::Stop()
{

}

}