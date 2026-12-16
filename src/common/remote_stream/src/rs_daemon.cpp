/**
 * @file rs_daemon.cpp
 * @brief RsDaemon facade 实现：封装配置加载、凭证生命周期、后端热切换、推流启停。
 *        抽取自 main.cpp + app_controller.cpp，main() 退化为薄壳。
 */

#include "rs_daemon.h"

#include <chrono>
#include <cstring>
#include <thread>
#include <unistd.h>

#include "app/app_config.h"
#include "app/app_controller.h"
#include "control_sink.h"
#include "log_sink.h"
#include "state_sink.h"
#include "token_provider.h"
#include "video_source.h"

namespace remote_stream {

    // =========================================================================
    //  PipelineHolder — pImpl，隐藏 StreamPipeline 等内部类型
    // =========================================================================

    class RsDaemon::PipelineHolder {
    public:
        AppConfig cfg;
        std::unique_ptr<ITokenProvider> token_provider;
        class StreamPipeline *pipeline = nullptr; // 前向声明，避免 include stream_pipeline.h
        bool running = false;
    };

    // =========================================================================
    //  构造 / 析构
    // =========================================================================

    RsDaemon::RsDaemon()
        : cfg_(std::make_unique<AppConfig>()),
          pipeline_(std::make_unique<PipelineHolder>()) {
        // 默认日志下沉：stderr
        log_sink_ = std::make_shared<StdioLogSink>();
        // 默认控制下沉：丢弃（独立进程无 EventBus 时安全）
        control_sink_ = std::make_shared<NullControlSink>();
        // 默认状态下沉：丢弃（独立进程无物模型时安全）
        state_sink_ = std::make_shared<NullStateSink>();
    }

    RsDaemon::~RsDaemon() {
        Stop();
        Fini();
    }

    // =========================================================================
    //  注入依赖
    // =========================================================================

    void RsDaemon::SetConfigPath(const std::string &path) {
        config_path_ = path;
    }

    void RsDaemon::SetVideoSource(std::shared_ptr<IVideoSource> source) {
        video_source_ = std::move(source);
    }

    void RsDaemon::SetControlSink(std::shared_ptr<IControlSink> sink) {
        control_sink_ = std::move(sink);
    }

    void RsDaemon::SetLogSink(std::shared_ptr<ILogSink> sink) {
        log_sink_ = std::move(sink);
    }

    void RsDaemon::SetStateSink(std::shared_ptr<IStateSink> sink) {
        state_sink_ = std::move(sink);
    }

    // =========================================================================
    //  生命周期
    // =========================================================================

    int RsDaemon::Run() {
        // ── 注入运行期参数 ──
        if (!sn_.empty()) cfg_->sn = sn_;
        if (!device_key_path_.empty()) cfg_->device_key_path = device_key_path_;

        // ── 加载配置 ──
        if (cfg_->Load() != 0) {
            if (log_sink_) {
                log_sink_->Log(LogLevel::ERROR, __FILE__, __LINE__,
                               "配置加载失败: %s", config_path_.c_str());
            }
            return -1;
        }

        // ── 创建 Token 提供者 ──
        token_provider_ = CreateTokenProvider(cfg_->transport_type);
        if (log_sink_) {
            log_sink_->Log(LogLevel::INFO, __FILE__, __LINE__,
                           "remote_stream 启动 transport=%s token_provider=%s",
                           cfg_->transport_type.c_str(), token_provider_->Name());
        }

        // ── 委托 AppController 进入主循环 ──
        AppController controller(*cfg_, std::move(token_provider_), force_enable_, state_sink_);
        controller_ = &controller;
        controller.Run();
        controller_ = nullptr;
        controller.Fini();

        return 0;
    }

    void RsDaemon::RunAsync() {
        if (running_) return;
        running_ = true;
        worker_ = std::thread(&RsDaemon::MainLoop, this);
    }

    void RsDaemon::NotifyConfigChanged() {
        // 与 Stop() 同款无锁访问模式：controller_ 只在 Run() 栈内有效（Run 返回即清空），
        // Run 未启动/已退出时判空跳过 → AppController 自然回落到 1s 轮询兜底。
        if (controller_) controller_->NotifyConfigChanged();
    }

    void RsDaemon::Stop() {
        stop_flag_.store(true);
        // 唤醒 AppController 主循环 + pipeline worker 线程（sleep + RunLoop 阻塞）
        if (controller_) controller_->Stop();
        if (worker_.joinable()) {
            worker_.join();
        }
        running_ = false;
    }

    void RsDaemon::Fini() {
        cfg_.reset();
        pipeline_.reset();
    }

    void RsDaemon::MainLoop() {
        Run();
    }

} // namespace remote_stream
