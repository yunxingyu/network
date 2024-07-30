#pragma once

#include <string>
#include <memory>
#include <functional>

class IotEnv;

enum FileType
{
    LOG_FILE = 0,
    MAP_FILE,
    OTA_FILE,
    VOICE_FILE
};

class IotCloudStorage;

class IotCloudStorageFactory
{
public:
    virtual std::shared_ptr<IotCloudStorage> CreateObj(IotEnv* env) = 0;
};

class IotCloudStorage
{
public:

    IotCloudStorage(IotEnv* env) : env_ptr_(env) {}

    virtual ~IotCloudStorage(){}

    virtual int OnInit() = 0;

    virtual int UploadFile(FileType file_type, const std::string& file_path, const std::string& exParam) = 0;

    virtual int DownLoadFile(FileType file_type,const std::string& file_path, const std::string& exParam) = 0;

    virtual void RegisterUploadProgress(std::function<void(int)>) = 0;

    virtual void RegisterDownLoadProgress(std::function<void(int)>) = 0;

    virtual void Stop() = 0;

protected:
    IotEnv* env_ptr_    {nullptr};
};