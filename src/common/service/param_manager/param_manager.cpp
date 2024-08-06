#include "param_manager.h"
#include "service_manager.h"
#include "iot_environment.h"

void ParamManager::OnInit()
{
    // 解析配置文件参数；
    param_handle_ptr_->OnInit(); 
    std::thread(&ParamManager::ParamMonitorThread, this).detach(); // 启动参数监控线程；
}

void ParamManager::ParamMonitorThread()
{
    while (is_monitor_thread_running_)
    {
        if(service_manager_ptr_->getIotEnv()->GetIotPlatformInfPtr()->IsConnected()){
            
        }
        std::this_thread::sleep_for(std::chrono::seconds(500));
    }
}