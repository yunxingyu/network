#include "aws_product.h"
#include "aws_iot.h"

void AwsProduct::OnInit()
{
    iot_env_ptr_ = std::make_shared<IotEnv>();
    iot_env_ptr_->setIotInterfacePtr<AwsIot>();
    iot_env_ptr_->OnInit();
}