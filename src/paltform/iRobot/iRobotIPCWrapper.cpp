#include "iRobotIPCWrapper.h"
#include <iostream>
#include <thread>
#include <chrono>

namespace LDSpace {

iRobotIPCWrapper::iRobotIPCWrapper()
    : running_(false) {
}

iRobotIPCWrapper::~iRobotIPCWrapper() {
    if (running_) {
        stopReceiveLoop();
    }
    deinit();
}

bool iRobotIPCWrapper::init(const std::string& send_path, const std::string& receive_path, irobotsdk_callback_config_t* callback) {
    send_path_ = send_path;
    receive_path_ = receive_path;

    init_params_.send_sock_path = send_path_.c_str();
    init_params_.receive_sock_path = receive_path_.c_str();

    bool bret = true;
    int result = irobotsdk_init(&init_params_, callback);
    if (result != 0) {
        std::cerr << "[ERROR] Failed to initialize iRobot SDK. Error code: " << result << std::endl;
        bret = false;
    }
    return bret;
}

void iRobotIPCWrapper::deinit() {
    irobotsdk_deinit();
}

int iRobotIPCWrapper::send(const std::string& json_str) {
    int result = irobotsdk_send_pdata(json_str.c_str());
    if (result != 0) {
        std::cerr << "[ERROR] Failed to send data. Error code: " << result << std::endl;
    }
    return result;
}

void iRobotIPCWrapper::startReceiveLoop() {
    if (running_) {
        std::cout << "[INFO] Receive loop is already running." << std::endl;
        return;
    }

    running_ = true;
    receive_thread_ = std::thread([]() {
        while (1) {
            int timeout = 1000;
            irobotsdk_receive_loop(&timeout);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    });

    receive_thread_.detach();  // 使用 detach 方便退出时自动回收
}

void iRobotIPCWrapper::stopReceiveLoop() {
    if (running_) {
        running_ = false;
        irobotsdk_stop_recv_loop();
        if (receive_thread_.joinable()) {
            receive_thread_.join();
        }
    }
}

} // namespace LDSpace