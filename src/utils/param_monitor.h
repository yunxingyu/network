#pragma once

/**
 * @file param_monitor.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <string>
#include <iostream>
#include <fstream>
#include <atomic>
#include <functional>

template <typename T>
class ParamMonitor
{
public:
    ParamMonitor() {}

    ParamMonitor(T val) {
        value = val;
    }

    /**
     * @brief 赋值操作，如果值发生变化，则调用回调函数，并设置is_changed为true
     * @param new_val 
     * @return ParamMonitor& 
     */
    ParamMonitor& operator=(const ParamMonitor& new_val) {
        if(value != (new_val.value)){
            if(check_fun_){
                if(!check_fun_(new_val.value)){
                    std::cout << "check failed" << std::endl;
                    return *this;
                }
            }
            value = (new_val.value);
            is_changed = true;
            if(changed_callback_){
                changed_callback_(new_val.value);
            }
        }
        return *this;
    }
    
    /**
     * @brief 赋值操作，如果值发生变化，则调用回调函数，并设置is_changed为true
     * @param new_val 
     * @return ParamMonitor& 
     */
    ParamMonitor& operator=(T new_val) {
        if(value != new_val){
            if(check_fun_){
                if(!check_fun_(new_val)){
                    std::cout << "check failed" << std::endl;
                    return *this;
                }
            }
            value = new_val;
            is_changed = true;
            if(changed_callback_){
                changed_callback_(new_val);
            }
        }
        return *this;
    }

    /** 
     *  @brief 获取值
     */
    T& operator()(){
        return value;
    }

    /**
     * @brief  判断值是否更改
     * @return true 
     * @return false 
     */
    explicit operator bool() const noexcept { 
        return is_changed; 
    }

    /**
     * @brief 重置is_changed为false
     */
    void reset() {
        is_changed = false;
    }

    /**
     * @brief 重置is_changed为false，并设置值为new_val
     * @param new_val 
     */
    void reset(T new_val) {
        value = new_val;
        is_changed = false;
    }

    /**
     * @brief 注册回调函数，当值发生变化时调用
     * @param callback 
     */
    void RegisterChangedCallback(std::function<void(T value)> callback) {
        changed_callback_ = std::move(callback);
    }

    void RegisterCheckFun(std::function<bool(T value)> fun) {
        check_fun_ = std::move(fun);
    }

private:
    T value;
    std::atomic<bool> is_changed {false};
    std::function<void(T value)> changed_callback_;
    std::function<bool(T value)> check_fun_;
};