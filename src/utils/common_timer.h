#pragma once

/**
 * @file common_timer.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 定时器
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <chrono>
#include <functional>
#include <thread>
#include <mutex>
#include <atomic>

class CommonTimer
{
public:
    CommonTimer(std::function<void()> func, int interval) : m_func(func), interval_(interval) {}
    ~CommonTimer(){running_ = false; }

    void Start(int interval)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        if(!running_){
            running_ = true;
            interval_ = interval;
            std::thread(&CommonTimer::Run,this).detach();
        }else{
            is_reset_ = true;
        }
    }
    void Stop()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
    }

private:
    void Run(){
        std::chrono::steady_clock::time_point end_time = std::chrono::steady_clock::now() + std::chrono::seconds(interval_);

        while (std::chrono::steady_clock::now() < end_time) {
            if(!running_){
                break;
            }
            if(is_reset_){
                end_time = std::chrono::steady_clock::now() + std::chrono::seconds(interval_);
                is_reset_ = false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if(std::chrono::steady_clock::now() >= end_time && m_func){
            m_func();
        }

        running_ = false;
    }

private:
    bool running_                   {false};
    std::atomic<bool> is_reset_     {true};
    std::function<void()> m_func;
    int interval_;

    std::mutex mutex_;
};