#pragma once

#include <functional>
#include <string>
#include <memory>
#include <thread>
#include <atomic>
extern "C" {
#include "irobotsdk.h"
}

namespace LDSpace {

class iRobotIPCWrapper {
public:

    iRobotIPCWrapper();
    ~iRobotIPCWrapper();

    /**
     * @brief 初始化 SDK
     * @param send_path 发送路径
     * @param receive_path 接收路径
     */
    bool init(const std::string& send_path, const std::string& receive_path, irobotsdk_callback_config_t* callback);

    /**
     * @brief 反初始化 SDK
     */
    void deinit();

    /**
     * @brief 发送 JSON 数据
     * @param json_str JSON 字符串
     */
    int send(const std::string& json_str);

    /**
     * @brief 启动接收线程
     */
    void startReceiveLoop();

    /**
     * @brief 停止接收线程
     */
    void stopReceiveLoop();

private:
    std::string send_path_;
    std::string receive_path_;
    irobotsdk_init_t init_params_;
    irobotsdk_callback_config_t callback_config_;

    std::thread receive_thread_;
    std::atomic<bool> running_;
};

} // namespace LDSpace