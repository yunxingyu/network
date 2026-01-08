#pragma once

#include <memory>
#include "cloud_upload_inf.h"
#include "data_common.h"
#include "aws_s3_platform.h"

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

class DataPointCloudHandle
{
public:
    DataPointCloudHandle();
    ~DataPointCloudHandle() {}

    void OnInit();

    /**
     * @brief 上传数据点文件
     * @param file_path 数据点文件路径
     * @return true 上传成功，false 上传失败
     */
    bool UploadDataPoint(const std::string& file_path);

private:
    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
    std::shared_ptr<ModelCloudStorage> upload_obj_     {nullptr};
};

