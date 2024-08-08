#include "product_base.h"
#include "iot_environment.h"
#include <memory>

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


class ProductFactory
{
public:
    static std::shared_ptr<ProductBase> CreateProduct()
    {
        return std::make_shared<AwsProduct>();
    }
};