#include <iostream>
#include "model_manager.h"
#include "aws_iot_platform.h"
#include "aws_s3_platform.h"
#include "irobot_iot_platform.h"

#include "ble_client.h"
#include "date_time.h"

#include <chrono>

bool g_running = false;

// static long long GetNow_Steady_Ms()
// {
// 	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
// }

// static long long GetNow_Steady_Sec()
// {
// 	return static_cast<long long>(GetNow_Steady_Ms() * 0.001f);
// }

int main(int argc, char *argv[]) {
    LOGD("hello. new iot. ...... ");
    g_running = true;
    // auto tt0 = GetNow_Steady_Sec();
    //std::shared_ptr<ModelIotNetwork> iot_network_ptr = std::make_shared<Aws::Iot::AwsIotPlatFrom>();
    std::shared_ptr<ModelIotNetwork> iot_network_ptr = std::make_shared<iRobot::Iot::iRobotIotPlatFrom>();
    std::shared_ptr<CloudStorageFactory> cloud_storage_factory_ptr = std::make_shared<AwsS3::AwsS3Factory>();
    std::shared_ptr<ModelBle> ble_model_ptr = std::make_shared<BleClient>();

    ModelManager::Instance()->SetIotNetWorkModel(iot_network_ptr);
    ModelManager::Instance()->SetCloudStorageFactory(cloud_storage_factory_ptr);
    ModelManager::Instance()->SetModelBle(ble_model_ptr);

    ModelManager::Instance()->OnInit();
    ModelManager::Instance()->Start();

    while (g_running) {
        SleepMs(1000 * 30);
        // LOGD("New iot. running. 20250218.  System boot:[%llds]. iot run:[%llds] ...... ", 
        //     GetNow_Steady_Sec(), (GetNow_Steady_Sec() - tt0));
    }

    return 0; 
}
