/**
 * @file app_config.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 推流节点运行时配置，从独立的 /userdata/mp_data/remote_stream.yaml 加载（yaml-cpp）。
 *        与割草机业务配置 mowpack_config.json / ShmCfg 解耦：避免 ShmCfg 128 字节截断
 *        与 task_manager 周期性全量 dump 覆盖。配置文件需由运维从模板
 *        remote_stream.yaml 创建（不做迁移、不兜底默认值，缺失即报错退出）。
 *        厂商无关字段 + 厂商专属子结构（AgoraCfg 等）；YAML 键名保持 agora_*
 *        前缀（工厂预置），仅在 C++ 内分层归组。
 * @version 0.1
 * @date 2026-06-29
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <string>

#include "transport_config.h"

namespace remote_stream {

    struct AppConfig {
        bool auto_join{false}; // 调试用：true=启动即拉起推流（只读，程序不写；量产常驻 false）

        /// 设备序列号（STS 凭证请求等需要）
        std::string sn;

        /// 设备证书私钥路径（凭证接口 LD-DEVICE-SIG-V1 签名用，与 AWS IoT MQTT
        /// 同一把 aws_mqtt.key）。宿主注入（RsDaemon::SetDeviceKeyPath，如
        /// MachineInfo::aws_key_path）优先；未注入时从 yaml 读取（独立部署）。
        std::string device_key_path;

        /// 是否按机器 SN 自动填充 sn 派生的频道/房间字段（默认 true）。
        /// false 时仅保证 sn 为机器 SN，保留 yaml 手工配置的频道/房间（共享频道场景）。
        bool sn_auto_fill{true};

        /// 传输后端选择（运行期），对应已注册的后端名，默认 "agora"
        std::string transport_type{"agora"};

        int32_t log_level{1}; // 0=DEBUG, 1=INFO, 2=WARN, 3=ERROR

        /// 无客户端超时自动停推（秒）：0 表示禁用超时，永不自动停推；
        /// >0 表示连续无观看者的时长超过此值后自动停推下线（仅内存，不写盘），避免浪费云网在线费。
        int32_t no_client_timeout_sec{10};

        /// IoT 指令 req_id（瞬态，仅用于状态上报回显）：新后端 Init 完成后随
        /// remote_stream_state 上报，前端据此精确确认「哪一条切换指令」已完成。
        std::string ctl_req_id;

        /// IoT 指令动作（瞬态，switch/start/stop）：auto_join 只读语义下，拉起/下线
        /// 意图经此字段传达（start/switch=拉起，stop=下线），程序不写 auto_join。
        std::string ctl_action;

        VideoParams video;     // 厂商无关
        AudioSinkParams audio; // 厂商无关

        AgoraCfg agora;   // 声网专属（仅 transport_type="agora" 时使用）
        KvsCfg kvs;       // AWS KVS 专属（仅 transport_type="kvs" 时使用）
        WebRtcCfg webrtc; // 自研 WebRTC 专属（transport_type="p2p"/"self_webrtc" 时使用）
        ZegoCfg zego;     // 即构专属（仅 transport_type="zego" 时使用）

        /// 返回当前 transport_type 对应的后端配置指针（pipeline 透传用）
        void *BackendConfig() {
            if (transport_type == "agora") return &agora;
            if (transport_type == "kvs") return &kvs;
            if (transport_type == "zego") return &zego;
            return &webrtc; // p2p / self_webrtc
        }

        /**
         * @brief 从 remote_stream.yaml 加载全部配置。
         *        文件不存在 / 解析失败 / 根节点非 map 均返回非 0（由 main 退出，不迁移、不兜底默认值）。
         * @return 0 成功，非 0 失败（调用方应退出）
         */
        int Load();

        /**
         * @brief 从指定路径加载配置（Load() 的底层实现，供出厂模板导入等场景使用）。
         *        宿主已注入 sn（如 MachineInfo::dev_sn）时以其为准；加载末尾按 sn
         *        填充身份字段（见 ApplyRuntimeSn）。
         * @return 0 成功，非 0 失败
         */
        int LoadFrom(const char *path);

        /**
         * @brief 按机器 SN 填充身份字段：sn / agora_channel / agora_rtm_uid /
         *        kvs_channel_name / webrtc_device_id / zego_room_id /
         *        zego_stream_id(= sn + "_1")。
         *        sn_auto_fill=false 时只更新 sn，不改频道/房间。
         */
        void ApplyRuntimeSn(const std::string &sn);

        /**
         * @brief 仅刷新运行时可变字段（auto_join、transport_type、token、license、audio、kvs.session_token）
         *        由 main 每秒调用；文件临时不可读（编辑/半写）时保持现状、不退出。
         * @return 0 成功
         */
        int Reload();
    };

    /// 默认配置文件路径（设备端固定位置）。
    constexpr const char *kDefaultConfigPath = "/userdata/mp_data/remote_stream.yaml";

    /**
     * @brief 原子写配置到 yaml：写 .tmp → 回读校验合法 YAML map → rename 覆盖。
     *        任一步失败清理临时文件，目标文件永远保持合法完整状态。
     *        主路径 Load/Reload 只读不写；本函数供配置下发 / 外部工具安全更新 yaml。
     * @return true 成功
     */
    bool WriteConfig(const char *path, const AppConfig &cfg);

} // namespace remote_stream