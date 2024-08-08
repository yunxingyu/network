#pragma once

/**
 * @file param_manager.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 参数管理器
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include "service_base.h"
#include "param_protocol.h"
#include "param_handle.h"
#include <memory>
#include <thread>

class ParamManager : public ServiceBase
{
private:
    /* data */
public:
    ParamManager(std::string name, ServiceManager *service_manager_ptr) : ServiceBase(name, service_manager_ptr) {
        param_handle_ptr_ = std::make_shared<ParamHandle>(service_manager_ptr);
    }
    ~ParamManager() {
        is_monitor_thread_running_ = false;
    }

    virtual void OnInit() override;

    // template <typename T>
    // void SetParam(T value)
    // {
    //     if(param_handle_ptr_){
    //         param_handle_ptr_->SetParam(value);
    //     }
    // }

    // template <typename T>
    // void GetParam(T& param)
    // {
    //     if(param_handle_ptr_){
    //         param_handle_ptr_->GetParam(param);
    //     }
    // }

    void GetAllParam(std::list<ParamProtocol::ParamAnyType>& param_lst)
    {
        if(param_handle_ptr_){
            param_handle_ptr_->GetAllParam(param_lst);
        }
    }

    void RegisterParamChangedCallback(std::function<void(std::list<ParamProtocol::ParamAnyType>&)>& callback)
    {
        param_changed_callback_lst_.push_back(std::move(callback));
    }

private:
    void ParamMonitorThread();

private:
    bool is_monitor_thread_running_ {true};

    std::vector<std::function<void(std::list<ParamProtocol::ParamAnyType>&)>> param_changed_callback_lst_;
    std::shared_ptr<ParamHandle> param_handle_ptr_  {nullptr};
};