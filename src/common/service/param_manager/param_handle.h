#pragma once

#include "param_handle.h"
#include "param_protocol.h"
#include "param_monitor.h"
#include <list>
#include <any>
#include <type_traits>
#include <utility>
#include <functional>
#include <mutex>

/**
 * @brief 注册监控参数的设置与获取方法
 * @param type 参数类型
 * @param value 监控变量
 */
#define MODIFY_MONITOR_PARAM_HANDLE(type, value) \
    void set_param(type data) \
    { \
        value = data;\
    }\
    void get_param(type& data) \
    { \
        data = value(); \
    }\

/**
 * @brief 注册非监控参数的设置与获取方法
 * @param type 参数类型
 * @param value 变量
 */
#define MODIFY_NO_MONITOR_PARAM_HANDLE(type, value) \
    void set_param(type data) \
    { \
        value = data;\
    }\
    void get_param(type& data) \
    { \
        data = value; \
    }\

class ServiceManager;

class ParamHandle
{
private:
    /* data */
public:
    ParamHandle(ServiceManager *service_manager_ptr) : service_manager_ptr_(service_manager_ptr) {}
    ~ParamHandle() {}

    /**
     * @brief 初始化参数
     */
    void OnInit();

    /**
     * @brief 注册参数设置获取方法
     */
    MODIFY_MONITOR_PARAM_HANDLE(ParamProtocol::ParamAntiLossSwitch, param_anti_loss_switch_)
    MODIFY_MONITOR_PARAM_HANDLE(ParamProtocol::ParamInDoorSwitch, param_in_door_switch_)
    MODIFY_MONITOR_PARAM_HANDLE(ParamProtocol::ParamLogSwitch, param_log_switch_)
    MODIFY_MONITOR_PARAM_HANDLE(ParamProtocol::ParamMowConfig, param_mow_config_)
    MODIFY_MONITOR_PARAM_HANDLE(ParamProtocol::ParamMusicPackage, param_music_package_)
    MODIFY_MONITOR_PARAM_HANDLE(ParamProtocol::ParamRainConfig, param_rain_config_)
    MODIFY_MONITOR_PARAM_HANDLE(ParamProtocol::ParamVolume, param_volume_)

    MODIFY_NO_MONITOR_PARAM_HANDLE(ParamProtocol::ParamFwConfig, param_fw_config_)

    /**
     * @brief 设置参数
     * @tparam T 
     * @param param 
     */
    // template <typename T>
    // void SetParam(T param)
    // {
    //     set_param(param);
    // }

    /**
     * @brief 获取参数
     * @tparam T 
     * @param param 
    //  */
    // template <typename T>
    // void GetParam(T& param)
    // {
    //     get_param(param);
    // }

    /**
     * @brief 获取所有参数列表
     * @param param_lst 
     */
    void GetAllParam(std::list<ParamProtocol::ParamAnyType>& param_lst);

    /**
     * @brief 获取发送更改参数列表
     * @param param_lst 
     */
    void GetChangedParam(std::list<ParamProtocol::ParamAnyType>& param_lst);

private:
    /**
     * @brief 写入参数到文件
     */
    void WriteParamToFile();

    /**
     * @brief 从文件读取参数
     */
    void ReadParamFromFile();

public:
    /**
     * @brief 监控参数变量
     */
    ParamMonitor<ParamProtocol::ParamAntiLossSwitch> param_anti_loss_switch_;
    ParamMonitor<ParamProtocol::ParamInDoorSwitch> param_in_door_switch_;
    ParamMonitor<ParamProtocol::ParamLogSwitch> param_log_switch_;
    ParamMonitor<ParamProtocol::ParamMowConfig> param_mow_config_;
    ParamMonitor<ParamProtocol::ParamMusicPackage> param_music_package_;
    ParamMonitor<ParamProtocol::ParamRainConfig> param_rain_config_;
    ParamMonitor<ParamProtocol::ParamVolume> param_volume_;
    ParamProtocol::ParamFwConfig  param_fw_config_; 

    std::mutex file_write_mutex_;
    ServiceManager *service_manager_ptr_    {nullptr};
};