#pragma once

/**
 * @file dev_shm.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 共享内存
 * @version 0.1
 * @date 2024-08-14
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <shm_cfg.h>
#include <shm_mod.h>
#include <data_common.h>
#include <data_protocol.h>

class DevShmObj
{
public:
    static ShmCfg dev_cfg_shm;   //参数配置flash
    static ShmMod dev_mod_shm;  //模块配置flash
};