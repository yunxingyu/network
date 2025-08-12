#include "irobot_iot_platform.h"
#include "irobot_ipc_wrapper.h"
#include "irobot_task_execute.h"
#include <iostream>
#include <cstring>
#include "ld_log.h"
#include "date_time.h"

namespace iRobot {

    namespace Iot {

        iRobotIotPlatFrom::iRobotIotPlatFrom() {
            // 创建IPC包装器
            ipc_wrapper_ = std::make_shared<LDSpace::iRobotIPCWrapper>();
            
            // 创建任务执行器，传入IPC包装器
            task_execute_ = std::make_shared<iRobotTaskExecute>(ipc_wrapper_);
        }

        iRobotIotPlatFrom::~iRobotIotPlatFrom() {
            if (task_execute_) {
                task_execute_->Stop();
            }
        }

        void iRobotIotPlatFrom::OnInit() {
            // 初始化任务执行器
            if (task_execute_) {
                task_execute_->Init();
            }
            
            // 初始化IPC客户端
            InitIpcClient();
        }

        void iRobotIotPlatFrom::Start() {
            // 启动任务执行器
            if (task_execute_) {
                task_execute_->Start();
            }
            
            // 启动IPC接收循环
            if (ipc_wrapper_) {
                ipc_wrapper_->startReceiveLoop();
            }
            
            LOGI("iRobot IoT Platform started");
        }

        void iRobotIotPlatFrom::Stop() {
            // 停止任务执行器
            if (task_execute_) {
                task_execute_->Stop();
            }
            
            // 停止IPC接收循环
            if (ipc_wrapper_) {
                ipc_wrapper_->stopReceiveLoop();
            }
            
            LOGI("iRobot IoT Platform stopped");
        }

        void iRobotIotPlatFrom::Reset() {
            Stop();
            SleepMs(1000);  // 等待1秒
            OnInit();
            Start();
            
            LOGI("iRobot IoT Platform reset");
        }

        void iRobotIotPlatFrom::PushData(const char *data, int len) {
            if (!data || len <= 0) {
                LOGE("Invalid data for PushData");
                return;
            }
            
            std::string data_str(data, len);
            LOGD("Pushing data: %s", data_str.c_str());
            
            // 通过IPC发送数据
            if (ipc_wrapper_) {
                int ret = ipc_wrapper_->send(data_str);
                if (ret != 0) {
                    LOGE("Failed to send data via IPC, error code: %d", ret);
                } else {
                    LOGD("Data sent successfully via IPC");
                }
            } else {
                LOGE("IPC wrapper is null, cannot send data");
            }
        }

        bool iRobotIotPlatFrom::IsConnected() {
            if (task_execute_) {
                return task_execute_->IsConnected();
            }
            return false;
        }

        void iRobotIotPlatFrom::InitIpcClient() {
            // 初始化IPC连接
            // 注意：实际的SDK初始化和回调注册在TaskExecute::Init()中完成
            // 这里只进行基本的检查和参数设置
            if (ipc_wrapper_) {
                LOGI("IPC wrapper created successfully");
            } else {
                LOGE("IPC wrapper is null");
            }
        }

    }

}
