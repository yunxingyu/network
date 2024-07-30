#pragma once

#include <iostream>
#include <memory>
#include <type_traits>
#include "iot_interface.h"
#include "iot_control_manager.h"
#include "iot_cloud_storage.h"

class IotEnv : public std::enable_shared_from_this<IotEnv>
{
public:
    IotEnv() {
        m_iot_ctrl_mng = std::make_shared<IotControlManager>(this);
    };

    template<class T, class = typename std::enable_if<std::is_base_of<IotInterface,T>::value>::type>
    void setIotInterfacePtr()
    {
        m_interface = std::make_shared<T>(this);
    }

    template<class T, class = typename std::enable_if<std::is_base_of<IotCloudStorage,T>::value>::type>
    void setIotCloudStorageFactory()
    {
        m_iot_cloud_factory = std::make_shared<T>(this);
    }

    void OnInit()
    {
        if(m_iot_ctrl_mng){
            m_iot_ctrl_mng->OnInit();
        }
        if(m_interface){
            m_interface->OnInit();
        }
    }

    std::shared_ptr<IotInterface> GetIotClientPtr()
    {
        return m_interface;
    }

    std::shared_ptr<IotControlManager> GetIotCtrlMngPtr()
    {
        return m_iot_ctrl_mng;
    }

    std::shared_ptr<IotCloudStorage> GetIotCloudStoragePtr()
    {
        return m_iot_cloud_factory->CreateObj(this);
    }

private:
    std::shared_ptr<IotInterface> m_interface           {nullptr};
    std::shared_ptr<IotControlManager> m_iot_ctrl_mng   {nullptr};
    std::shared_ptr<IotCloudStorageFactory> m_iot_cloud_factory   {nullptr};
};
