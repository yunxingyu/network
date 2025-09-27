#pragma once

#include <functional>
#include <string>

namespace LDSpace {

    class LD4GModuleManager {
    public:
        LD4GModuleManager();

        ~LD4GModuleManager();

        /*
            NetworkConfig::CheckNetworkState() 	 循环调用本接口。不要开新线程，AT指令可能会有问题。
            这里处理重启逻辑。
            会检测网络，可能会耗时。
        */
        void Run();

        /*
            设置当前网络
            CNM_NULL    = 0,    // 无效
            CNM_STA     = 1,    // STA
            CNM_4G      = 2,    // 4G
            CNM_AP      = 3,    // AP
            就是 		NetworkConfig的	cur_net_model_
        */
        void SetCurrNetModel(const int newCNM);

        /*
            设置iot连接状态  。  SetIOTConnect(iot_->IsConnected());
        */
        void SetIOTConnect(bool state);

        void SetIOTURL(const std::string &url) { mstrUrl = url; }

        void Connect24GNet(); // 这里只记录时间

        void RegisterOpt4GFdCallback(std::function<bool(bool)> callback) { mOpt4GFdCallback = callback; }

        int Get4GRSSI() {return m4GRSSI;}
        int Check4GRegisterStatus()  {return m4GRegisterStatus;}

    private:
        // 发送AT指令，回复放在response中
        bool sendATCommandAndCheckResult(const std::string &atCmd, std::string &response);

        // 重启4G模块
        bool reset4GModule();

        // 处理重置逻辑。
        void dealResetOpt();

        // 清除一些参数
        void cleanResetParam();

        bool openOrClose4GFd(bool open);
        bool check4GFdIsOpen() { return m4GFd != -1;}

        // 检测网络状态 .为true表示网络正常
        bool netStatusIsOk();

        void checkout4GStatus();

        void praseCEREG(const std::string &str);
        void praseCSQ(const std::string &str);

        void dealRebootAlgorithmBoard();
        long long getPrevResetTime();
        bool setResetTime(long long ts, int flag);

        std::function<bool(bool)> mOpt4GFdCallback = nullptr;
        bool biotConnect = false;
        std::string mstrUrl = "";
        int mprevCNM = 0;               // 上一个网络状态
        int mcurrCNM = 0;               // 当前使用的网络模式	  就是 		NetworkConfig的	cur_net_model_
        long long mprevResetTsMs = 0;   // 上一次重启时间
        long long mNeedResetTsMs = 0;   // 下一次重启的时间戳
        int mresetCount = 0;            // 已经重连的次数
        int mNetErrorCount = 0;         // 网络异常的次数。大于4次才开始重置。
        bool mIsRegistered = false;     // 是否注册到网络
        int mSignalStrength = 0;        // 信号强度（RSSI）
        long long mResetTsMs = 0;       // 重置的时间戳
        bool bNeedOpen4GFdFlag = false; // 是否需要打开4G的fd
        long long nConnect24GNetTsMs {0};   // 尝试连接4G的时间戳
        long long nReboot4GModuleTsMins {0}; // 重启4G模块的时间戳
        int m4GRSSI = -1;
        int m4GRegisterStatus = -2;
        int m4GFd = -1;
        std::string m4GModuleCommName = "";
    };
}
