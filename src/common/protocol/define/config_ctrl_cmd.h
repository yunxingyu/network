#pragma once

/**
 * @file service_protocol.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 设备服务协议
 * 注意：当前nlohmann/json不支持optional类型,使用optional时不要使用NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT宏初始化json数据
 * @version 0.2
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include <variant>
#include <optional>

#pragma pack(push, 1)  // 1字节对齐

namespace LDCtrlCmd
{

/**
 * @brief 配网
 */
struct DistributionNet
{
    std::string ssid; // 网络名称
    std::string password; // 网络密码
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(DistributionNet, ssid, password)

struct MowPatternParam {
    std::optional<int> mow_count;      // 割草次数
    std::optional<int> cutter_level;   // 刀盘转速
    std::optional<int> mow_speed;      // 行走速度
    std::optional<int> path_space;     // 弓子间距
};

/**
 * @brief 参数配置
 */
struct ParamSet {
    std::optional<int> volume; // 音量
    std::optional<int> mow_count; // 割草次数
    std::optional<int> mow_mode; // 割草模式
    std::optional<int> cutter_height; // 割草高度
    std::optional<int> mow_head;        // 切割角度
    std::optional<int> rid_switch;      // 骑线开关
    std::optional<int> rain_switch; // 雨量回充开关
    std::optional<int> rain_continue_time; // 断点续割时间
    std::optional<int> anti_loss_switch; // 防丢开关
    std::optional<int> log_switch; // 日志开关
    std::optional<int> indoor_switch; // 室内开关
    std::optional<int> drc_switch; // drc上传日志开启
    std::optional<int> enable_adaptive_head;    // 自适应角度开关
    std::optional<int> nest_switch;             // 窝边割草开关
    std::optional<int> work_mode;               // 工作模式
    std::optional<MowPatternParam> mow_collect;     // 集草参数
    std::optional<MowPatternParam> mow_sweep;       // 集落叶参数
    std::optional<MowPatternParam> mow_shred;       // 碎草参数
    std::optional<int> restore_default;             // 恢复默认参数
};

struct DeviceConfig
{
    std::optional<int> log_switch;          // 日志开关
    std::optional<int> indoor_switch;       // 室内开关
    std::optional<int> rain_switch;         // 雨量回充开关
    std::optional<int> rain_continue_time;  // 断点续割时间
    std::optional<int> anti_loss_switch;    // 防丢开关
    std::optional<int> anti_loss_radius;    // 防丢半径
    std::optional<int> pobctl_switch;       // 视觉避障开关
    std::optional<int> pobctl_level;        // 视觉避障等级
    std::optional<int> volume;              // 音量
    std::optional<int> camera_switch;       // 相机异常继续干开关
    std::optional<int> child_lock_switch;   // 儿童锁开关
};

struct NetConfig
{
    std::optional<int> wifi_switch;         // wifi开关
    std::optional<int> fourg_switch;        // 4g开关
};

struct NestParamSet
{
    std::optional<int> mow_count;          // 窝边割草次数
    std::optional<int> cutter_height;      // 窝边割草高度
    std::optional<int> pobctl_switch;      // 窝边割草避障开关
    std::optional<int> pobctl_level;       // 窝边割草避障等级
    std::optional<int> cutter_level;       // 刀盘转速挡位
};

/**
 * @brief 语言设置：S3服务有效
 */
// 1中文，2英语，3德语，4意大利语，5西班牙语，6澳大利亚语
enum class Language
{
    CHINESE = 1,    // 中文
    ENGLISH = 2,    // 英语
    GERMAN = 3,     // 德语
    ITALIAN = 4,    // 意大利语    
    SPANISH = 5,    // 西班牙语
    AUSTRALIAN = 6, // 澳大利亚语
    FRENCH = 7, // 法语
};

#if IOT_PLATFORM == AWS_IOT
/*******S3服务有效 ******/
struct VoiceSet
{
    //Language music_package;       //
    std::string version;
    std::string category;   // S3桶名称
    std::string music_url;
    std::string music_md5;
    std::string english_name;
    std::string sex;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(VoiceSet, version, category, music_url, music_md5, english_name, sex)
//NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(VoiceSet, music_package, category, music_url, music_md5)
#else
struct VoiceSet
{
}
#endif

/**
 * @brief 请求上报所有参数
 */
struct GetAllProperty
{};

/**
 * @brief 设置RTK基站
 * @param rtk_base_state RTK基站选择 1 自建站| 2 nrtk站| 3 自建站+nrtk站
 * @param nrtk_base_sdk NRTK基站厂商选择 1 六分SDK| 2 华测SDK| 3 真点SDK
 */
struct CtlRtkBaseSet {
    std::optional<int> rtk_base_state;
    std::optional<int> nrtk_base_sdk;
};

/**
 * @brief 请求RTK星图信息
 */
struct ReqRtkBaseInfo {};

/**
 * @brief 校准位置信息
 * @param lat 纬度
 * @param lon 经度
 * @param time 时间
 */
struct SyncPosition {
    std::string lat;
    std::string lon;
    int time;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(SyncPosition, lat, lon, time)

/**
 * @brief 查询 mp_data 指定目录的文件列表（分页）
 * @param request_id 后端生成的16位小写hex请求标识，上报须原样返回
 * @param directory 协议目录名（txt_log/rtk_log/drc_log）
 * @param offset 起始下标
 * @param limit 本页最多返回文件数
 */
struct ReqMpDataList {
    std::string request_id;
    std::string directory;
    int offset = 0;
    int limit = 50;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ReqMpDataList, request_id, directory, offset, limit)

/**
 * @brief 上传指定 mp_data 文件（后端下发相对 /mnt/UDISK/mp_data 的路径，最多5个）
 * @param request_id 后端生成的16位小写hex请求标识，上报须原样返回
 */
struct UploadMpDataFile {
    std::string request_id;
    std::vector<std::string> files;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(UploadMpDataFile, request_id, files)

}

#pragma pack(pop)