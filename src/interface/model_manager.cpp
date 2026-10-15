#include "model_manager.h"

/**
 * @brief 注册Iot平台接口
 */
void ModelManager::SetIotNetWorkModel(std::shared_ptr<ModelIotNetwork> iot_network_ptr)
{
    iot_network_ptr_ = iot_network_ptr;
}

/**
 * @brief 注册云存储接口
 */
void ModelManager::SetCloudStorageFactory(std::shared_ptr<CloudStorageFactory> cloud_storage_factory_ptr)
{
    cloud_storage_factory_ptr_ = cloud_storage_factory_ptr;
}

/**
 * @brief 注册蓝牙接口
 */
void ModelManager::SetModelBle(std::shared_ptr<ModelBle> ble_model_ptr) {
    ble_model_ptr_ = ble_model_ptr;
}

void ModelManager::SetRemoteStreamModel(std::shared_ptr<IModelRemoteStream> rs_ptr) {
    remote_stream_ptr_ = rs_ptr;
}

void ModelManager::OnInit() {
    if (service_manager_ptr_) {
        service_manager_ptr_->OnInit();
    }

    if(iot_network_ptr_){
        iot_network_ptr_->OnInit();
    }

    if(ble_model_ptr_) {
        ble_model_ptr_->OnInit();
    }

    if(remote_stream_ptr_) {
        remote_stream_ptr_->OnInit();
    }
}

void ModelManager::Start() {
    if (service_manager_ptr_) {
        service_manager_ptr_->Start();
    }
    if (ble_model_ptr_) {
        ble_model_ptr_->Start();
    }
    if (remote_stream_ptr_) {
        remote_stream_ptr_->Start();
    }
}

void ModelManager::Stop() {
    if (remote_stream_ptr_) {
        remote_stream_ptr_->Stop();
    }
    if (ble_model_ptr_) {
        ble_model_ptr_->Stop();
    }
    if (iot_network_ptr_) {
        iot_network_ptr_->Stop();
    }
}

std::shared_ptr<ModelIotNetwork> ModelManager::IotNetWorkModel()
{
    return iot_network_ptr_;
}

std::shared_ptr<ModelCloudStorage> ModelManager::CreateCloudStorageModel(){
    return cloud_storage_factory_ptr_->CreateObj();
}

std::shared_ptr<ModelBle> ModelManager::BleModel()
{
    return ble_model_ptr_;
}

std::shared_ptr<IModelRemoteStream> ModelManager::RemoteStreamModel()
{
    return remote_stream_ptr_;
}