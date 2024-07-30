#include "product_base.h"
#include "iot_env.h"

class AwsProduct : public ProductBase
{
private:
    /* data */
public:
    AwsProduct(){}
    ~AwsProduct(){}

    virtual void OnInit() override;

private:
    std::shared_ptr<IotEnv> iot_env_ptr_    {nullptr};
};
