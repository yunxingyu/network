#include <iostream>

class IotEnv;

class iotBle
{
public:

    iotBle(IotEnv* env) : env_ptr_(env) {}

    virtual ~iotBle(){}

    virtual void OnInit() = 0;

    virtual void Start() = 0;

    virtual void Stop() = 0;

protected:
    IotEnv* env_ptr_    {nullptr};
};
