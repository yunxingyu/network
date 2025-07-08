#include "irobot_iot_platform.h"
#include "iRobotIPCWrapper.h"
#include <iostream>

namespace iRobot {

    namespace Iot {

        int my_pdata_callback(const char *json_str) {
            // if (json_str) {
            //     std::cout << "[Callback] Received packet, length: [" << std::strlen(json_str) << "], content:" << json_str << std::endl;
            // }
            return 0;
        }

        iRobotIotPlatFrom::iRobotIotPlatFrom() {
        }

        iRobotIotPlatFrom::~iRobotIotPlatFrom() {}

        int iRobotIotPlatFrom::my_pdata_callback_ex(const char *json_str) {
            return 0;
        }

        void iRobotIotPlatFrom::OnInit()  {
            // TODO. 这里要研究一下怎么传入成员函数。
            irobotsdk_callback_config_t callback_config = {
                my_pdata_callback};
            m_ipc.init(IROBOTSDK_DEFAULT_UPSTREAM_SOCKET_PATH, IROBOTSDK_DEFAULT_DOWNSTREAM_SOCKET_PATH, &callback_config);
            m_ipc.startReceiveLoop();
        }

        void iRobotIotPlatFrom::Start()  {
        }

        void iRobotIotPlatFrom::Stop()  {
        }

        void iRobotIotPlatFrom::Reset()  {
        }

        void iRobotIotPlatFrom::PushData(const char *data, int len)  {

            m_ipc.send(data);
        }

    }

}
