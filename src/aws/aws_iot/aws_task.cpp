#include "aws_task.h"

AwsTask::AwsTask()
{
    progress_map_ = {
        {"volume_ctl", std::bind(&AwsTask::progress_volume_config, this, std::placeholders::_1)}
    };
}

AwsTask::~AwsTask() 
{

}

void AwsTask::OnInit(std::shared_ptr<IotControlManager>& iot_control_manager)
{
    iot_ctrl_mng_ptr_ = iot_control_manager;
}

int AwsTask::ExecuteTask(const std::string& topic, const std::string& msg)
{
    // 解析msg
    /*
    ....
    */
    std::string cmd = "volume_ctl";
    std::string data = "0";

    auto itor = progress_map_.find(cmd);  
    if(itor != progress_map_.end()){
       return itor->second(data);
    }
    return -1;
}

int AwsTask::progress_volume_config(const std::string& msg)
{
    int volume = 20;
    VolumeCtrlData ctrl_data;
    ctrl_data.volume = volume;
    if(iot_ctrl_mng_ptr_){
        iot_ctrl_mng_ptr_->process_cmd(ctrl_data);
    }
    return -1;
}