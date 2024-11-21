/**
 * @file ble_package_processor.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 蓝牙数据处理（封装解析校验加密解密）
 * @version 0.1
 * @date 2024-11-08
 * 
 * @copyright Copyright (c) 2024
 * 
 */

#pragma once

#include "ld_ble_protocol.h"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <iostream>
#include "aes128.h"
#include "ld_log.h"

class BlePackageProcessor {
public:
    BlePackageProcessor(/* args */);
    ~BlePackageProcessor();

    /**
     * @brief 是否为ACK包
     * 
     * @param ble_package 
     * @return true 
     * @return false 
     */
    bool IsAckPack(LDBleSubPackage &ble_package);

    /**
     * @brief 单包数据解析数据
     * 
     * @param data 
     * @param len 
     * @param ble_package 
     * @param err_msg 
     * @return true 
     * @return false 
     */
    bool ParseData(uint8_t *data, int len, LDBleSubPackage &ble_package, std::string &err_msg);

    /**
     * @brief 将对包进行组装
     * 
     * @param ble_total_package 
     * @param ble_package 
     * @return true 
     * @return false 
     */
    bool AllPacketsReceived(LDBleTotalPackage &ble_total_package, LDBleSubPackage &ble_package);

    std::string BuildResponseCode(int code);

    /**
     * @brief 单包打包
     * 
     * @param pack_header 
     * @param src_data 
     * @param src_offset 
     * @param src_len 
     * @param pack_data 
     */
    void BuildPacket(LDBleHeader &pack_header, const char *src_data, int src_offset, int src_len, LDBleSendPackage &pack_data);

    /**
     * @brief 总包加载
     * 
     * @param data 
     * @param len 
     * @param pack_type 
     * @param pack_cmd 
     * @param data_vec 
     * @return true 
     * @return false 
     */
    bool BuildAllPacket(const char *data, int len, uint8_t pack_type, uint8_t pack_cmd, std::vector<LDBleSendPackage> &data_vec);

private:
    /**
     * @brief 加密AES-128m数据位16字节整数倍
     * 
     * @param data 
     * @param len 
     */
    void AES_ENCRYPT(uint8_t *data, int len);

    /**
     * @brief 解密AES-128m数据位16字节整数倍
     * 
     * @param data 
     * @param len 
     */
    void AES_DECRYPT(uint8_t *data, int len);

};
