#include <aws/crt/Api.h>
#include <aws/crt/UUID.h>
#include <aws/crt/mqtt/Mqtt5Packets.h>
#include <aws/iot/Mqtt5Client.h>

#include <thread>
#include <functional>
#include <vector>


using namespace Aws::Crt;


struct AwsMqttConfigParm{
    Aws::Crt::String cert_path;
    Aws::Crt::String ca_path;
    Aws::Crt::String key_path;
    Aws::Crt::String host_curl;
    Aws::Crt::String sn;
    uint32_t host_port;
};

using suberCallbackFun = std::function<void(const std::string& topic, const std::string& payload)>;
using connectCallbackFun = std::function<void(bool)>;

class AwsMqttClient
{

public:
    explicit AwsMqttClient(AwsMqttConfigParm& aws_param, std::vector<Aws::Crt::String>& suber_topic_ls);
    ~AwsMqttClient(){}

    void RegisterSuberCallBack(suberCallbackFun& suber_callback);

    void RegisterConnectCallBack(connectCallbackFun& connect_callback);

    void StartReconneted();

    void Start();

    void Stop();

    bool Publish(const std::string& topic, const std::string& message);
private:
    class Impl;
    std::shared_ptr<Impl> impl_ {nullptr};
};


