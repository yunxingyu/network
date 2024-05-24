/**
 * @file application_frame.h
 * @author gyf (you@domain.com)
 * @brief 
 * @version 0.1
 * @date 2023-04-16
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */

#ifndef APPLICATION_FRAME_
#define APPLICATION_FRAME_

#include "ble_client.h"

#include <mutex>
#include <string>


#define APPFRAME ApplicationFrame::GetInstance()

class ApplicationFrame {
public:
    ApplicationFrame();
    static ApplicationFrame *GetInstance();

    void Init();

    void Start();

    void Stop();

    void BleServiceHandler(const std::string topic_param, const std::string &event_id);

private:
    ~ApplicationFrame();
    void LoadConfig();
    static ApplicationFrame *instance_;
    static std::mutex m_mutex_;

    // ble client
    BleClient* ble_client_;
};


#endif