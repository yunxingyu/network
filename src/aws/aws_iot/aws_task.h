#include <iostream>
#include <map>
#include <functional>
#include <memory>
#include "iot_control_manager.h"

class AwsTask {
public:
    AwsTask();
    ~AwsTask();

    void OnInit(std::shared_ptr<IotControlManager>& iot_control_manager);

    int ExecuteTask(const std::string& topic, const std::string& msg);
private:
    int progress_volume_config(const std::string& msg);

private:
    std::map<const::std::string, std::function<int(const std::string& msg)>> progress_map_;
    std::shared_ptr<IotControlManager> iot_ctrl_mng_ptr_     {nullptr};
};