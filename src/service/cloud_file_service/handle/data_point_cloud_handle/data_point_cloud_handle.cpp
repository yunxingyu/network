#include "data_point_cloud_handle.h"
#include "file_utils.h"
#include "ld_log.h"
#include "platform_type.h"
#include "model_manager.h"
#include "machine_info.h"
#include "date_time.h"
#include "default_config.h"
#include <nlohmann/json.hpp>

DataPointCloudHandle::DataPointCloudHandle() : 
    upload_inf_ptr_(std::make_shared<CloudUploadInf>()), 
    upload_obj_(ModelManager::Instance()->CreateCloudStorageModel()) {
    LOGW("DataPointCloudHandle: upload_obj_:%p", upload_obj_.get());
}

void DataPointCloudHandle::OnInit() {}

bool DataPointCloudHandle::UploadDataPoint(const std::string& file_path) {
    // 检查文件是否存在
    if (!FileUtils::FileExist(file_path)) {
        LOGW("DataPointCloudHandle::UploadDataPoint: file not exist: %s", file_path.c_str());
        return false;
    }

    // 检查文件大小
    int64_t file_size = FileUtils::GetFileSize(file_path);
    if (file_size <= 0) {
        LOGW("DataPointCloudHandle::UploadDataPoint: file size is 0: %s", file_path.c_str());
        return false;
    }

    // 构建上传参数
    std::string upload_param;
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_req;
        upload_req.category = "device";
        upload_req.sub_category = "data_point";
        
        // 生成文件名：data_point_设备SN_时间戳.json
        std::string file_name = "data_point_" + MachineInfo::dev_sn + "_" + 
                               std::to_string(GetSystemTickSec()) + ".json";
        upload_req.file_name = file_name;
        upload_req.file_type = S3_FILE_TYPE_DATA_POINT;
        upload_param = nlohmann::json(upload_req).dump();
    } else {
        LOGW("DataPointCloudHandle::UploadDataPoint: unsupported platform type");
        return false;
    }

    // 执行上传
    LOGI("DataPointCloudHandle::UploadDataPoint: start upload, file: %s, size: %lld", file_path.c_str(), file_size);
    bool result = upload_inf_ptr_->StartUpload(upload_param, file_path, 0);
    
    LOGI("DataPointCloudHandle::UploadDataPoint: upload result: %d, file: %s", result, file_path.c_str());
    
    return result;
}

