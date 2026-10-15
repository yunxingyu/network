/**
 * @file video_source.h
 * @brief 视频源抽象接口（依赖反转）。
 *        rs_core 定义此接口；宿主侧提供实现（ShmVideoSourceAdapter / 文件源 / 测试桩）。
 *        本头文件仅含 C++ 标准类型，不依赖任何平台 SDK 头（守红线）。
 */

#pragma once

#include <cstdint>
#include <stddef.h>

namespace remote_stream {

    /// 一帧原始视频（YUV），数据指向实现内部缓冲区
    struct VideoFrame {
        const uint8_t *data{nullptr};
        size_t len{0};
        uint64_t timestamp_us{0};
        int width{0};
        int height{0};
    };

    /**
     * @brief 视频源抽象接口。
     *
     * 宿主侧实现（如 ShmVideoSourceAdapter）负责从共享内存/文件/测试模式获取帧；
     * rs_core 的 pipeline 只依赖本接口，不感知帧来源。
     */
    class IVideoSource {
    public:
        virtual ~IVideoSource() = default;

        /// 初始化视频源
        /// @param width, height 输出实际分辨率（编码器初始化前确认尺寸）
        /// @return 0 成功，负数失败
        virtual int Init() = 0;

        /// 释放资源
        virtual void Deinit() = 0;

        /// 非阻塞取帧
        /// @param out 输出视频帧（data 指向内部缓冲区，调用方不应持有过久）
        /// @return 0 成功，-1 无数据，其他负数错误
        virtual int Pop(VideoFrame &out) = 0;

        /// 获取视频源实际分辨率
        /// @return 0 成功，负数失败（如共享内存暂无数据）
        virtual int GetActualSize(int &width, int &height) = 0;
    };

} // namespace remote_stream
