/**
 * @file rs_daemon.h
 * @brief RsDaemon facade：封装 remote_stream 全部运行时逻辑（配置加载、凭证生命周期、
 *        后端热切换、推流启停），对外仅暴露 5 个设置方法 + RunAsync/Stop。
 *        main() 退化为薄壳；network 宿主可直接持有 RsDaemon 实例。
 */

#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <thread>

namespace remote_stream {

    // 前置声明（依赖反转接口）
    class IVideoSource;
    class IControlSink;
    class ILogSink;
    class IStateSink;
    struct AppConfig;
    class ITokenProvider;
    class AppController;

    /**
     * @brief remote_stream 守护类。初始化后调用 RunAsync() 进入后台轮询线程。
     *
     * 使用方式（独立进程）：
     *   RsDaemon daemon;
     *   daemon.SetConfigPath("/userdata/mp_data/remote_stream.yaml");
     *   daemon.SetVideoSource(std::make_shared<ShmVideoSourceAdapter>());
     *   daemon.SetControlSink(std::make_shared<EventBusControlSink>());
     *   daemon.SetLogSink(std::make_shared<LdLogSink>());
     *   daemon.RunAsync();   // 后台线程启动，立即返回
     *   daemon.Stop();        // 通知退出并 join
     *
     * 使用方式（network 内嵌）：
     *   同上，但不调用 RunAsync —— network 的 ServiceManager 线程直接调 Run()。
     */
    class RsDaemon {
    public:
        RsDaemon();
        ~RsDaemon();

        // ── 注入依赖（RunAsync 之前调用）──

        /// 设置配置文件路径（默认 /userdata/mp_data/remote_stream.yaml）
        void SetConfigPath(const std::string &path);

        /// 注入视频源（必须，否则 Init 阶段报错）
        void SetVideoSource(std::shared_ptr<IVideoSource> source);

        /// 注入控制指令下沉（可选；未注入则控制消息被丢弃）
        void SetControlSink(std::shared_ptr<IControlSink> sink);

        /// 注入日志下沉（可选；未注入则使用默认 stderr 输出）
        void SetLogSink(std::shared_ptr<ILogSink> sink);

        /// 注入状态上报下沉（可选；未注入则使用默认 NullStateSink 丢弃）。
        /// network 宿主注入 DevModelStateSink，推流状态直写物模型（不经 EventBus）。
        void SetStateSink(std::shared_ptr<IStateSink> sink);

        /// 强制启用推流（对应 CLI -e，调试用）
        void SetForceEnable(bool v) { force_enable_ = v; }

        /// 设置设备序列号（KVS STS 凭证请求等需要）
        void SetSn(const std::string &sn) { sn_ = sn; }

        /// 设置设备证书私钥路径（凭证接口 LD-DEVICE-SIG-V1 签名用，
        /// 与 AWS IoT MQTT 同一把 aws_mqtt.key；留空则用 yaml device_key_path）
        void SetDeviceKeyPath(const std::string &path) { device_key_path_ = path; }

        // ── 生命周期 ──

        /// 阻塞运行（同步），直到 Stop() 被调用
        int Run();

        /// 启动后台线程，立即返回
        void RunAsync();

        /// 配置变更即时唤醒（宿主侧调用）：透传给 AppController 打断 yaml 轮询等待。
        /// 仅 notify，任何线程可安全调用；Run 未运行/已退出时判空跳过（回落 1s 轮询）。
        void NotifyConfigChanged();

        /// 通知退出并等待线程结束
        void Stop();

        /// 释放资源（Run/Stop 之后调用）
        void Fini();

    private:
        void MainLoop();

        std::string config_path_{"/userdata/mp_data/remote_stream.yaml"};
        std::shared_ptr<IVideoSource> video_source_;
        std::shared_ptr<IControlSink> control_sink_;
        std::shared_ptr<ILogSink> log_sink_;
        std::shared_ptr<IStateSink> state_sink_; // 状态上报下沉（默认 NullStateSink 丢弃）
        bool force_enable_{false};
        std::string sn_;
        std::string device_key_path_;

        // 内部状态（pImpl，不暴露到头文件）
        std::unique_ptr<AppConfig> cfg_;
        std::unique_ptr<ITokenProvider> token_provider_;
        class PipelineHolder;
        std::unique_ptr<PipelineHolder> pipeline_;
        AppController *controller_{nullptr}; // 信号处理函数需调 Stop() 唤醒 pipeline 线程

        std::atomic<bool> stop_flag_{false};
        std::thread worker_;
        bool running_{false};
    };

} // namespace remote_stream
