#include <iostream>
#include <memory>
#include "mqtt_client.h"

using namespace Aws::Iot;

void test_aws_client()
{
    AwsMqttClient aws_client;
    AwsMqttConfigParam config_param;
    config_param.ca_file = "/oem/mowpack/bin/certs/aws_mqtt.ca";
    config_param.cert_file = "/oem/mowpack/bin/certs/aws_mqtt.cert";
    config_param.key_file = "/oem/mowpack/bin/certs/aws_mqtt.key";
    config_param.sn = "24217HGE001A0020";
    config_param.host = "a2bhy9nr7jkgaj-ats.iot.us-east-1.amazonaws.com";
    config_param.host_port = 8883;

    config_param.will_topic = "$aws/things/24217HGE001A0020/shadow/name/devstatus/update";
    config_param.will_payload = "{\"state\":{\"reported\":{\"devStatus\":\"offline\"}}}";

    std::string suber_topic = "$aws/things/24217HGE001A0020/shadow/name/service12/update";
    config_param.suber_topics.push_back(suber_topic);
    
    aws_client.OnInit(config_param);

    AwsMqttConnectCallBack con_fun = [](bool bConnected){
        std::string str_con = bConnected ? "connected" : "disconnected";
        std::cout << "mqtt client is " << str_con << std::endl;
    };

    AwsMqttMessageCallBack suber_fun = [](const std::string &topic, const std::string &payload){
        std::cout << "topic: " << topic << " payload: " << payload << std::endl;
    };

    aws_client.RegisterConnectionCallback(con_fun);
    aws_client.RegisterMessageCallback(suber_fun);
    aws_client.Start();

    int cout = 0;
    while (cout < 1000)
    {
        cout++;
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));

        if(cout %15 == 0){
            aws_client.Stop();
        }

        if(cout %20 == 0){
            aws_client.Stop();
            if(!aws_client.Reset("a2bhy9nr7jkgaj-ats.iot.us-east-1.amazonaws.com"))
            {
                std::cout << "reset failed" << std::endl;
            }
        }

        std::string will_payload = "{\"state\":{\"reported\":{\"count\":"+ std::to_string(cout) +"}}}";
        std::cout << "will_payload: " << will_payload<< std::endl;
        aws_client.Publish("$aws/things/24217HGE001A0020/shadow/name/devstatus/update", will_payload);
    }
};

class A
{
public:
    virtual void OnInit() = 0;

    virtual void exec_cmd(){
        std::cout << "A exec_cmd" << std::endl;
    }
};

class B : public A
{
public:
    void OnInit() override
    {
        std::cout << "OnInit" << std::endl;
    }

    template<typename T>
    void exec_cmd(T data){
        std::cout << "B exec_cmd" << std::endl;
    }
};

int main() {
    // test_aws_client();
    std::shared_ptr<A> a_ptr = std::make_shared<B>();

    // int dd = 91;
    // static_cast<B*>(a_ptr.get())->exec_cmd(dd);
    
    return 0;
}