#include "product_base.h"
#include "iot_environment.h"

class AwsProduct : public ProductBase
{
private:
    /* data */
public:
    AwsProduct(){}
    ~AwsProduct(){}

    virtual void OnInit() override;

private:
    std::shared_ptr<IotEnvironment> iot_env_ptr_    {nullptr};
};
