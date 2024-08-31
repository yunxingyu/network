#pragma once

#include <cstdio>
#include <cstdint>
#include <map>
#include <cstring>
#include <vector>
#include <iostream>
#include <nlohmann/json.hpp>
#include "aes128.h"
#include "ld_log.h"

#define PACK_HEARD_LEN 10
#define MIN_PACK_LEN 12
#define MAX_PACK_LEN 156
#define MAX_PACK_DATA_LEN 144
#define AES_MIN_DATA_LEN        (16)

#define AES_KEY                 0x1a9e0c97, 0xe922c847, 0xd934f781, 0x1e9c0215


#define ACK_PACK_TYPE 0x01

// uint8_t y[4] -> uint32_t x
#define LOAD32H(x, y) \
  do { (x) = ((uint32_t)((y)[0] & 0xff)<<24) | ((uint32_t)((y)[1] & 0xff)<<16) | \
             ((uint32_t)((y)[2] & 0xff)<<8)  | ((uint32_t)((y)[3] & 0xff));} while(0)

// uint32_t x -> uint8_t y[4]
#define STORE32H(x, y) \
  do { (y)[0] = (uint8_t)(((x)>>24) & 0xff); (y)[1] = (uint8_t)(((x)>>16) & 0xff);   \
       (y)[2] = (uint8_t)(((x)>>8) & 0xff); (y)[3] = (uint8_t)((x) & 0xff); } while(0)

// --------------------------------------------------------------
//                          CRC16校验
// --------------------------------------------------------------
static const uint8_t chCRCHTalbe[] = // CRC 校验数组
    {0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
     0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1,
     0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1,
     0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40};

static const uint8_t chCRCLTalbe[] = // CRC 校验数组
    {0x00, 0xC0, 0xC1, 0x01, 0xC3, 0x03, 0x02, 0xC2, 0xC6, 0x06, 0x07, 0xC7, 0x05, 0xC5, 0xC4, 0x04, 0xCC, 0x0C,
     0x0D, 0xCD, 0x0F, 0xCF, 0xCE, 0x0E, 0x0A, 0xCA, 0xCB, 0x0B, 0xC9, 0x09, 0x08, 0xC8, 0xD8, 0x18, 0x19, 0xD9,
     0x1B, 0xDB, 0xDA, 0x1A, 0x1E, 0xDE, 0xDF, 0x1F, 0xDD, 0x1D, 0x1C, 0xDC, 0x14, 0xD4, 0xD5, 0x15, 0xD7, 0x17,
     0x16, 0xD6, 0xD2, 0x12, 0x13, 0xD3, 0x11, 0xD1, 0xD0, 0x10, 0xF0, 0x30, 0x31, 0xF1, 0x33, 0xF3, 0xF2, 0x32,
     0x36, 0xF6, 0xF7, 0x37, 0xF5, 0x35, 0x34, 0xF4, 0x3C, 0xFC, 0xFD, 0x3D, 0xFF, 0x3F, 0x3E, 0xFE, 0xFA, 0x3A,
     0x3B, 0xFB, 0x39, 0xF9, 0xF8, 0x38, 0x28, 0xE8, 0xE9, 0x29, 0xEB, 0x2B, 0x2A, 0xEA, 0xEE, 0x2E, 0x2F, 0xEF,
     0x2D, 0xED, 0xEC, 0x2C, 0xE4, 0x24, 0x25, 0xE5, 0x27, 0xE7, 0xE6, 0x26, 0x22, 0xE2, 0xE3, 0x23, 0xE1, 0x21,
     0x20, 0xE0, 0xA0, 0x60, 0x61, 0xA1, 0x63, 0xA3, 0xA2, 0x62, 0x66, 0xA6, 0xA7, 0x67, 0xA5, 0x65, 0x64, 0xA4,
     0x6C, 0xAC, 0xAD, 0x6D, 0xAF, 0x6F, 0x6E, 0xAE, 0xAA, 0x6A, 0x6B, 0xAB, 0x69, 0xA9, 0xA8, 0x68, 0x78, 0xB8,
     0xB9, 0x79, 0xBB, 0x7B, 0x7A, 0xBA, 0xBE, 0x7E, 0x7F, 0xBF, 0x7D, 0xBD, 0xBC, 0x7C, 0xB4, 0x74, 0x75, 0xB5,
     0x77, 0xB7, 0xB6, 0x76, 0x72, 0xB2, 0xB3, 0x73, 0xB1, 0x71, 0x70, 0xB0, 0x50, 0x90, 0x91, 0x51, 0x93, 0x53,
     0x52, 0x92, 0x96, 0x56, 0x57, 0x97, 0x55, 0x95, 0x94, 0x54, 0x9C, 0x5C, 0x5D, 0x9D, 0x5F, 0x9F, 0x9E, 0x5E,
     0x5A, 0x9A, 0x9B, 0x5B, 0x99, 0x59, 0x58, 0x98, 0x88, 0x48, 0x49, 0x89, 0x4B, 0x8B, 0x8A, 0x4A, 0x4E, 0x8E,
     0x8F, 0x4F, 0x8D, 0x4D, 0x4C, 0x8C, 0x44, 0x84, 0x85, 0x45, 0x87, 0x47, 0x46, 0x86, 0x82, 0x42, 0x43, 0x83,
     0x41, 0x81, 0x80, 0x40};

static uint16_t CRC16_Cal(uint16_t inital, const uint8_t *pchMsg, int32_t offset, uint16_t wDataLen) {
    uint8_t chCRCHi = (inital >> 8);
    uint8_t chCRCLo = (inital & 0xff);
    uint16_t wIndex;
    pchMsg += offset;
    while (wDataLen--) {
        wIndex  = chCRCLo ^ *pchMsg++;
        chCRCLo = chCRCHi ^ chCRCHTalbe[wIndex];
        chCRCHi = chCRCLTalbe[wIndex];
    }
    return ((chCRCHi << 8) | chCRCLo);
}

const uint8_t common_empty_data[MIN_PACK_LEN] = {0x55, 0xaa, 0x02, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

struct LDBleData
{
    char data[MAX_PACK_DATA_LEN];
    int data_len; 
};

struct LDBleHeader
{
    uint8_t pack_cmd;       //指令ID
    uint8_t pack_type;      //包类型 0x01:指令包， 0x01:数据包
    uint8_t pack_total;     //总包个数
    uint8_t pack_id;        //包ID
};

// 单包数据
struct LDBleSubPackage{
    LDBleHeader pack_header;
    LDBleData pack_data;
};

//总包数据
struct LDBleTotalPackage
{
    uint8_t pack_total;     //总包数
    uint8_t pack_cmd;       //指令ID
    uint8_t pack_type;      //包类型 0x01:指令包， 0x01:数据包
    std::map<uint8_t, LDBleData> data_map;
};

struct LDBleSendPackage
{
    char data[MAX_PACK_LEN];
    int data_len; 
};

class LDParseData
{
public:

// 是否为ACK包
static bool IsAckPack(LDBleSubPackage& ble_package)
{
    if(ble_package.pack_header.pack_type == (uint8_t)ACK_PACK_TYPE){
        return true;
    }
    return false;
}

// 单包数据解析数据
static bool parse_ble_data(uint8_t* data, int len, LDBleSubPackage& ble_package, std::string& err_msg)
{
    char err_buff[256] = {0};
    if(len < MIN_PACK_LEN){
        sprintf(err_buff, "data len is too short %d < 12", len);
        err_msg = err_buff;
        return false;
    }

    // TODO: 校验数据头
    if((uint8_t)data[0] != (uint8_t)0x55 || (uint8_t)data[1] != (uint8_t)0xaa){
        sprintf(err_buff, "data head is not correct %02x %02x", (uint8_t)data[0], (uint8_t)data[1]);
        err_msg = err_buff;
        return false;
    }

    uint8_t pack_type   = (uint8_t)data[2];  // 包类型
    uint8_t pack_cmd    = (uint8_t)data[3];  // 指令ID
    uint8_t pack_total  = (uint8_t)data[4];  // 总包数
    uint8_t pack_id     = (uint8_t)data[5];  // 包序号
    uint8_t data_len    = (uint8_t)data[6];  // 加密后数据长度
    uint8_t data_len2   = (uint8_t)data[7];  // 加密前数据长度

    // TODO: 校验数据长度
    if(len != MIN_PACK_LEN + data_len){
        sprintf(err_buff, "data len is not correct recv_len[%d] != pack_len[%d]", len, MIN_PACK_LEN + data_len);
        err_msg = err_buff;
        return false;
    }

    if(data_len2 > data_len){
        sprintf(err_buff, "data len is not correct data_len2[%d] > data_len[%d]", data_len2, data_len);
        err_msg = err_buff;
        return false;
    }

    // TODO: 校验数据包序号
    if (pack_id > pack_total){
        sprintf(err_buff, "data pack_id is not correct pack_id[%d] > pack_total[%d]", pack_id, pack_total);
        err_msg = err_buff;
        return false;
    }

    // TODO: AES-128 解密
    AES_128_decrypt((uint8_t*)data + PACK_HEARD_LEN, data_len);

    // TODO: 校验数据尾
    uint16_t crc = CRC16_Cal(0xFFFF, (uint8_t *)data, 2, len-4);
    if(crc != ((uint16_t)data[len-2] << 8) + (uint16_t)data[len-1]){
        sprintf(err_buff, "data crc is not correct %04x != %04x", crc, ((uint16_t)data[len-2] << 8) + (uint16_t)data[len-1]);
        err_msg = err_buff;
        return false;
    }

    // TODO: 存储数据包
    LDBleHeader pack_header;
    pack_header.pack_type = pack_type;
    pack_header.pack_cmd = pack_cmd;
    pack_header.pack_total = pack_total;
    pack_header.pack_id = pack_id;

    ble_package.pack_header = pack_header;
    memcpy(ble_package.pack_data.data, (char*)data + PACK_HEARD_LEN, data_len2);
    ble_package.pack_data.data_len = data_len2;

    return true;
}


/**
 * @brief 将对包进行组装
 * @param ble_total_package
 * @param ble_package 
 * @return true 是否接收到完整的包
 * @return false 
 */
static bool is_finish_recv_allData(LDBleTotalPackage& ble_total_package, LDBleSubPackage& ble_package)
{
    if(ble_package.pack_header.pack_id == 1){
        //载入数据包
        ble_total_package.pack_cmd = ble_package.pack_header.pack_cmd;
        ble_total_package.pack_total = ble_package.pack_header.pack_total;
        ble_total_package.pack_type = ble_package.pack_header.pack_type;
        ble_total_package.data_map.clear();
        ble_total_package.data_map.emplace(ble_package.pack_header.pack_id, ble_package.pack_data);

        LOGI("start first pack data, pack_cmd = %02x, pack_total = %d", ble_package.pack_header.pack_cmd, ble_package.pack_header.pack_total);
    }
    else{
        if(ble_package.pack_header.pack_cmd != ble_total_package.pack_cmd){
            LOGE("pack_cmd is not same, old_cmd = %02x, new_cmd = %02x", ble_total_package.pack_cmd, ble_package.pack_header.pack_cmd);
            return false;
        }

        if(ble_package.pack_header.pack_total != ble_total_package.pack_total){
            LOGE("pack_total is not same, old_total = %d, new_total = %d", ble_total_package.pack_total, ble_package.pack_header.pack_total);
            return false;
        }
        ble_total_package.data_map.emplace(ble_package.pack_header.pack_id, ble_package.pack_data);
    }

    if(ble_total_package.pack_total == ble_total_package.data_map.size()){
        LOGI("pack data is complete, pack_cmd = %02x, pack_total = %d", ble_total_package.pack_cmd, ble_total_package.pack_total);
        return true;
    }

    return false;
}

// 打包ACK包
static void pack_empty_data(char data[], int len, uint8_t pack_type,  uint8_t pack_cmd)
{
    if(len < MIN_PACK_LEN){
        return;
    }
    memcpy((char*)data, (char*)common_empty_data, MIN_PACK_LEN);
    data[2] = pack_type;
    data[3] = pack_cmd;

    uint16_t crc = CRC16_Cal(0xFFFF, (uint8_t *)(data), 2, MIN_PACK_LEN-4);
    char msg_buff[64];
    sprintf(msg_buff, "data crc is %04x", crc);
    LOGI("%s", msg_buff);

    int crc_pos =  PACK_HEARD_LEN;
    data[crc_pos] = (char)((crc >> 8) & 0x00ff);;
    data[crc_pos+1] = (char)(crc & 0x00ff);
}

static std::string parse_response_data(int code)
{
    nlohmann::json json_data = {{"code", code}};
    return json_data.dump();
}

// 单包打包
static void pack_one_data(LDBleHeader& pack_header, const char* src_data, int src_offset, int src_len, LDBleSendPackage& pack_data)
{
    memset(pack_data.data, 0, MAX_PACK_LEN);
    // 数据16字节对齐
    uint8_t re_len = src_len % 16;
    uint8_t data_len = src_len;
    if(re_len != 0){
        data_len = src_len + 16 - re_len;
    }
    uint8_t data_len2 = src_len;
    std::cout << "data_len = " << data_len << ", data_len2 = " << data_len2 << std::endl;

    uint8_t cur_pack_total_len = MIN_PACK_LEN + data_len;

    pack_data.data_len = cur_pack_total_len;
    
    //数据组包
    pack_data.data[0] = (char)0x55;
    pack_data.data[1] = (char)0xaa;
    pack_data.data[2] = (char)pack_header.pack_type;
    pack_data.data[3] = (char)pack_header.pack_cmd;
    pack_data.data[4] = (char)pack_header.pack_total;
    pack_data.data[5] = (char)pack_header.pack_id;
    pack_data.data[6] = (char)data_len;
    pack_data.data[7] = (char)data_len2;
    pack_data.data[8] = (char)0x00;
    pack_data.data[9] = (char)0x00;

    if(src_len == 0){
        //校验和
        pack_data.data[10] = (char)0x00;
        pack_data.data[11] = (char)0x00;
        return;
    }

    // 数据拷贝
    memcpy(pack_data.data + PACK_HEARD_LEN, src_data + src_offset, src_len);
    
    //校验和
    uint16_t crc = CRC16_Cal(0xFFFF, (uint8_t *)(pack_data.data), 2, cur_pack_total_len-4);
    char msg_buff[64];
    sprintf(msg_buff, "data crc is %04x", crc);
    LOGI("%s", msg_buff);

    int crc_pos =  PACK_HEARD_LEN + data_len;
    pack_data.data[crc_pos] = (char)((crc >> 8) & 0x00ff);
    pack_data.data[crc_pos+1] = (char)(crc & 0x00ff);

    // AES加密
    AES_128_encrypt((uint8_t*)pack_data.data + PACK_HEARD_LEN, data_len);
    return;
}

// 总包加载
static bool pack_total_data(const char* data, int len, uint8_t pack_cmd, std::vector<LDBleSendPackage>& data_vec)
{
    if(len > MAX_PACK_DATA_LEN*255){
        LOGE("data len is too long, len = %d", len);
        return false;
    }

    if(len == 0){
        LDBleSendPackage pack_data;
        pack_data.data_len = MIN_PACK_LEN;
        memset(pack_data.data, 0, MAX_PACK_LEN);

        int pack_len = MIN_PACK_LEN;
        pack_empty_data(pack_data.data, pack_len, (uint8_t)0x01, (uint8_t)pack_cmd);

        data_vec.push_back(pack_data);
        return true;
    }

    uint8_t total_cnt = (len) / MAX_PACK_DATA_LEN + 1;
    for(uint8_t i = 0; i < total_cnt; i++){

        LDBleHeader pack_header;
        pack_header.pack_cmd = pack_cmd;
        pack_header.pack_type = 0x01;
        pack_header.pack_total = total_cnt;
        pack_header.pack_id = (i+1);

        uint8_t data_len = MAX_PACK_DATA_LEN;
        if(i == total_cnt-1){
            data_len = len - (total_cnt-1)*MAX_PACK_DATA_LEN;
        }
        std::cout << "data_len = " << data_len << std::endl;

        LDBleSendPackage pack_data;
        pack_one_data(pack_header, data, i*MAX_PACK_DATA_LEN , data_len, pack_data);
        data_vec.push_back(pack_data);
    }
    return true;
}

// 加密AES-128m数据位16字节整数倍
static void AES_128_encrypt(uint8_t *data, int len)
{
    if(len % 16 != 0)
    {
        return;
    }

    // AES-128加密矩阵
    uint32_t aes_key[AES_KEY_SIZE] = {AES_KEY};
    uint32_t exp_Key[AES_EXPKEY_SIZE] = {0};
    AES_keyschedule_enc(aes_key, exp_Key);

    for(int i = 0; i < len; i+= 16) {
        
        // 转换为4个整数
        uint32_t aes_in[4] = {0};
        // printf("aes_in: ");
        for(int n = 0; n < 4; n++){
            LOAD32H(*(aes_in+n), data + 4*n);
            // printf(" %08x ", *(aes_in+n));
        }
        // printf("\n");

        uint32_t aes_out[4] = {0};
        AES_encrypt((uint32_t *)&aes_in, (uint32_t *)&aes_out, exp_Key);

        // 写入数据
        // printf("aes_out: ");
        for(int m = 0; m < 4; m++){
            STORE32H(*(aes_out+m), data + 4*m);
            // printf(" %08x ", *(aes_out+m));
        }
        // printf("\n");
    }
}

// 解密AES-128m数据位16字节整数倍
static void AES_128_decrypt(uint8_t *data, int len)
{
    if(len % 16 != 0)
    {
        return;
    }

    // AES-128加密矩阵
    uint32_t aes_key[AES_KEY_SIZE]    = {AES_KEY};
    uint32_t exp_Key[AES_EXPKEY_SIZE] = {0};
    AES_keyschedule_dec(aes_key, exp_Key);

    for(int i = 0; i < len; i+= 16) {
        
        // 转换为4个整数
        uint32_t aes_in[4] = {0};
        // printf("aes_in: ");
        for(int n = 0; n < 4; n++){
            LOAD32H(*(aes_in+n), data + 4*n);
            // printf(" %08x ", *(aes_in+n));
        }
        // printf("\n");

        uint32_t aes_out[4] = {0};
        AES_decrypt((uint32_t *)&aes_in, (uint32_t *)&aes_out, exp_Key);

        // 写入数据
        // printf("aes_out: ");
        for(int m = 0; m < 4; m++){
            STORE32H(*(aes_out+m), data + 4*m);
            // printf(" %08x ", *(aes_out+m));
        }
        // printf("\n");
    }
}


};