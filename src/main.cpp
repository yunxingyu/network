#include <iostream>
#include "model_manager.h"
#include "aws_iot_platform.h"
#include "aws_s3_platform.h"
#include "irobot_iot_platform.h"

#include "ble_client.h"
#include "date_time.h"
#include "remote_stream_service/remote_stream_service.h"

#include <chrono>
#include <cstdlib>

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
    // OpenSSL CA 证书：toolchain 硬编码了编译机路径，设备上必须覆盖。
    // 必须在 main 第一行设，因为 OpenSSL 作为共享库加载时（进程启动）就已读取该环境变量。
    setenv("SSL_CERT_FILE", "/etc/ssl/certs/ca-certificates.crt", 1);

    LOGD("hello. new iot. ....... ");
    g_running = true;
    // auto tt0 = GetNow_Steady_Sec();

    // 根据编译时定义的IOT_PLATFORM_NAME选择IoT平台
    std::shared_ptr<ModelIotNetwork> iot_network_ptr;

#ifdef IOT_PLATFORM_NAME
    #if IOT_PLATFORM_NAME == 1
        LOGI("Using AWS IoT platform");
        iot_network_ptr = std::make_shared<Aws::Iot::AwsIotPlatFrom>();
    #elif IOT_PLATFORM_NAME == 2
        LOGI("Using iRobot IoT platform");
        iot_network_ptr = std::make_shared<iRobot::Iot::iRobotIotPlatFrom>();
    #else
        LOGW("Unknown IOT_PLATFORM_NAME: %d, defaulting to AWS IoT", IOT_PLATFORM_NAME);
        iot_network_ptr = std::make_shared<Aws::Iot::AwsIotPlatFrom>();
    #endif
#else
    LOGI("No IOT_PLATFORM_NAME defined, defaulting to AWS IoT");
    iot_network_ptr = std::make_shared<Aws::Iot::AwsIotPlatFrom>();
#endif

    std::shared_ptr<CloudStorageFactory> cloud_storage_factory_ptr = std::make_shared<AwsS3::AwsS3Factory>();
    std::shared_ptr<ModelBle> ble_model_ptr = std::make_shared<BleClient>();
    std::shared_ptr<RemoteStreamService> rs_ptr = std::make_shared<RemoteStreamService>();

    ModelManager::Instance()->SetIotNetWorkModel(iot_network_ptr);
    ModelManager::Instance()->SetCloudStorageFactory(cloud_storage_factory_ptr);
    ModelManager::Instance()->SetModelBle(ble_model_ptr);
    ModelManager::Instance()->SetRemoteStreamModel(rs_ptr);

    ModelManager::Instance()->OnInit();
    ModelManager::Instance()->Start();

    while (g_running) {
        SleepMs(1000 * 30);
        // LOGD("New iot. running. 20250218.  System boot:[%llds]. iot run:[%llds] ...... ",
        //     GetNow_Steady_Sec(), (GetNow_Steady_Sec() - tt0));
    }

    return 0;
}
