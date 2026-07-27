#pragma once

#include <functional>
#include <string>

namespace LDSpace {
    // AT指令执行结果
    enum AT_CMD_RESULT {
        AT_CMD_RESULT_NULL = 0,      // 无效
        AT_CMD_RESULT_SUCCESS = 1,   // 成功
        AT_CMD_RESULT_FAILED = 2,    // 失败
        AT_CMD_RESULT_TIMEOUT = 3,   // 超时
    };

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

        void SetIOTURL(const std::string &url) { m_str_url_ = url; }

        void Connect24GNet(); // 这里只记录时间

        void RegisterOpt4GFdCallback(std::function<bool(bool)> callback) { m_opt_4g_fd_callback_ = callback; }

        int Get4GRSSI() {return m_4g_rssi_;}
        int Check4GRegisterStatus()  {return m_4g_register_status_;}

    private:
        /**
         * @brief 发送AT指令，回复放在response中
         * 
         * @param atCmd 
         * @param response 
         * @return AT_CMD_RESULT 
         */
        AT_CMD_RESULT sendATCommandAndCheckResult(const std::string &atCmd, std::string &response);

        // 重启4G模块
        bool reset4GModule();

        // 处理重置逻辑。
        void dealResetOpt();

        // 清除一些参数
        void cleanResetParam();

        bool OpenOrClose4GFd(bool open);
        bool check4GFdIsOpen() { return m_4g_fd_ != -1;}

        // 检测网络状态 .为true表示网络正常
        bool netStatusIsOk();

        // 通过4G接口检测网络状态 .为true表示4G网络正常
        bool net4GStatusIsOk();

        /**
         * @brief 读取4G模块状态
         * 读取+CEREG: 注册状态
         * 读取+CSQ: 信号强度
         * 读取+QCCID: 卡号
         * 读取+CGDCONT: 网络配置
         * 
         * @return AT_CMD_RESULT 
         */
        AT_CMD_RESULT checkout4GStatus();

        void praseCEREG(const std::string &str);
        void praseCSQ(const std::string &str);
        void praseQCCID(const std::string &str);

        /**
         * @brief 处理重启算法板逻辑
         * 
         * @param is_force_reset 是否强制重启 true: 强制重启 false: 正常重启
         * @return void
         */
        void dealRebootAlgorithmBoard(bool is_force_reset = false);
        long long getPrevResetTime();
        bool setResetTime(long long ts, int flag);

        std::function<bool(bool)> m_opt_4g_fd_callback_ = nullptr;
        bool is_iot_connect_ = false;
        std::string m_str_url_ = "";
        int m_prev_cnm_ = 0;               // 上一个网络状态
        int m_curr_cnm_ = 0;               // 当前使用的网络模式	  就是 		NetworkConfig的	cur_net_model_
        long long m_prev_reset_ts_ms_ = 0;   // 上一次重启时间
        long long m_need_reset_ts_ms_ = 0;   // 下一次重启的时间戳
        int m_reset_count_ = 0;            // 已经重连的次数
        int m_net_error_count_ = 0;         // 网络异常的次数。大于4次才开始重置。
        bool is_registered_ = false;     // 是否注册到网络
        int m_signal_strength_ = 0;        // 信号强度（RSSI）
        long long m_reset_ts_ms_ = 0;       // 重置的时间戳
        bool is_need_open_4g_fd_ = false; // 是否需要打开4G的fd
        long long n_connect_to_4g_net_ts_ms_ {0};   // 尝试连接4G的时间戳
        long long n_reboot_4g_module_ts_mins_ {0}; // 重启4G模块的时间戳
        int m_4g_rssi_ = -1;
        int m_4g_register_status_ = -2;
        int m_4g_fd_ = -1;
        std::string module_comm_name_ = "";
    };
}
