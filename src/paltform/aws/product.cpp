#include "product.h"
#include "aws_iot_platform.h"


void AwsProduct::OnInit()
{
    iot_env_ptr_ = std::make_shared<IotEnvironment>();
    iot_env_ptr_->SetIotPlatformInfPtr<Aws::Iot::AwsIotPlatFrom>();
    // iot_env_ptr_->OnInit();
}