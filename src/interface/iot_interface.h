#pragma once

#include <string>
#include <memory>

class IotEnv;

enum PubDevDataType{
    DEV_STATUS = 0,
    DEV_CONFIG,
};

class IotInterface
{
public:

    IotInterface(IotEnv* env) : env_ptr_(env) {}

    virtual ~IotInterface(){}

    virtual void OnInit() = 0;

    virtual void Start() = 0;

    virtual void Stop() = 0;

    virtual void Reset() = 0;

    virtual void PubDevData(PubDevDataType data_type, const std::string& data) = 0;

protected:
    IotEnv* env_ptr_    {nullptr};
};
