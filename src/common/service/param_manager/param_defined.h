

#pragma once
#include <string>
#include <variant>

/**
 * @brief 注册参数
 * @note 需要定义一个结构体，包含一个类型为type的成员变量data，以及一个重载的==运算符
 * @param name 结构体名称
 * @param type 参数类型 如：int、float、std::string等
 * @note 使用示例：
 * @code PARAM_REGISTER(TEST, int)
 */
#define PARAM_REGISTER(name, type) \
    struct name{ \
        type data; \
        bool operator==(const name& config) \
        {  \
            if (this->data == config.data)      \
                return true;                    \
            return false;           \
        }                     \
        bool operator!=(const name& config)     \
        {   \
            if (this->data != config.data )     \
                return true;                    \
            return false;                       \
        }                                       \
    };\

/**
 * @brief 注册所有参数
 */
#define PARAM_ALL_REGISTER(...) \
    using ParamAnyType = std::variant<__VA_ARGS__>; \

/**
 * @brief 设备割草配置
 */
struct MowConfig
{
    int mow_count; // 割草次数
    int mow_mode; // 割草模式 0：普通；1：高效
    int cutter_height; // 割草高度

    bool operator==(const MowConfig& config)
    {
        if (this->mow_count == config.mow_count &&
            this->mow_mode == config.mow_mode &&
            this->cutter_height == config.cutter_height)
        {
            return true;
        }
        return false;
    }

    bool operator!=(const MowConfig& config)
    {
        if (this->mow_count != config.mow_count ||
            this->mow_mode != config.mow_mode ||
            this->cutter_height != config.cutter_height)
        {
            return true;
        }
        return false;
    }
};

/**
 * @brief 设备雨水配置
 */
struct RainConfig
{
    int rain_switch; // 雨水检测
    int rain_continue_time; // 断点续割时间

    bool operator==(const RainConfig& config)
    {
        if (this->rain_continue_time == config.rain_continue_time &&
            this->rain_switch == config.rain_switch)
        {
            return true;
        }
        return false;
    }

    bool operator!=(const RainConfig& config)
    {
        if (this->rain_continue_time != config.rain_continue_time ||
            this->rain_switch != config.rain_switch)
        {
            return true;
        }
        return false;
    }
};

/**
 * @brief 硬件版本号
 */
struct FwConfig
{
    std::string system_version; // 系统版本
    int main_board;             // 主板
    int exten_board;            // 扩展板
    int rtk_base;               // RTK基座

    bool operator==(const FwConfig& config)
    {
        if (this->system_version == config.system_version &&
            this->main_board == config.main_board &&
            this->exten_board == config.exten_board &&
            this->rtk_base == config.rtk_base)
        {
            return true;
        }
        return false;
    }

    bool operator!=(const FwConfig& config)
    {
        if (this->system_version != config.system_version ||
            this->main_board != config.main_board ||
            this->exten_board != config.exten_board ||
            this->rtk_base != config.rtk_base)
        {
            return true;
        }
        return false;
    }
};



