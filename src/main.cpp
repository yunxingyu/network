#include <iostream>
#include "aws_iot_platform.h"
#include "iot_environment.h"
#include "aws_s3_platform.h"
#include "iot_ble_inf.h"
#include "ble_client.h"
#include "date_time.h"

bool g_running = false;

int main(int argc, char *argv[]) {
    std::cout << "Hello, World!" << std::endl;
    g_running = true;

    std::shared_ptr<IotEnvironment>  iot_env_ptr_ = std::make_shared<IotEnvironment>();
    iot_env_ptr_->SetIotCloudStorageFactory<AwsS3::AwsS3Factory>();
    iot_env_ptr_->SetIotPlatformInfPtr<Aws::Iot::AwsIotPlatFrom>();

    std::shared_ptr<BleClient> ble_client_ = std::make_shared<BleClient>(iot_env_ptr_.get());
    iot_env_ptr_->setBleInfPtr<BleClient>(ble_client_);

    // iot_env_ptr_->OnInit();
    // iot_env_ptr_->Start();

    while (g_running) {

        SleepMs(200);

    }

    return 0; 
}