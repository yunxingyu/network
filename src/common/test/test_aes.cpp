#include "ld_ble_parse_data.h"
#include <iostream>
#include <stdio.h>
#include <cstring>

#ifdef USE_OPENSSL
#include <openssl/evp.h>
#include <openssl/aes.h>
#endif

void TEST_parse_data(uint8_t* data, int data_len)
{
    LDBleSubPackage ble_package;
    std::string err_msg;
    if(!LDParseData::parse_ble_data((uint8_t*)data, data_len, ble_package, err_msg)){
        std::cout << "parse ble data failed: " << err_msg<< std::endl;
    }

    std::string str = std::string(ble_package.pack_data.data, ble_package.pack_data.data_len);
    std::cout << "str: " << str << std::endl;
}

void TEST_send_data(const char* data, int data_len)
{
    printf("pack data: ");
    for (int j = 0; j < data_len; j++)
    {
        printf("%02x ", (uint8_t)(*(data + j)));
    }
    printf("\n");

    std::vector<LDBleSendPackage> data_vec;
    if(!LDParseData::pack_total_data(data, data_len, uint8_t(0x01), uint8_t(0x01), data_vec)){
        std::cout << "pack total data failed" << std::endl;
    }

    for(auto &pack_data : data_vec){
        
        printf("decrypt data: ");
        char* data_char = pack_data.data;
        for (int j = 0; j < pack_data.data_len; j++)
        {
            printf("%02x ", (uint8_t)(*(data_char + j)));
        }
        printf("\n");

        LDBleSubPackage ble_package;
        std::string err_msg;
        if(!LDParseData::parse_ble_data((uint8_t*)pack_data.data, pack_data.data_len, ble_package, err_msg)){
            std::cout << "parse ble data failed: " << err_msg<< std::endl;
        }

        printf("pack data: ");
        char* end_char = ble_package.pack_data.data;
        int end_len = ble_package.pack_data.data_len;
        for (int j = 0; j < end_len; j++)
        {
            printf("%02x ", (uint8_t)(*(end_char + j)));
        }
        printf("\n");
    }
}

void TEST_AES()
{
    uint8_t or_data[] = {0x0f, 0xa1, 0x10, 0xb8, 0xb7, 0x0f, 0x40, 0x5e, 0x7a, 0x39, 0x9b, 0x16, 0x2d, 0x76, 0x4b, 0xb4, 0x44, 0xe2, 0xa7, 0x89, 0x06, 0x3f, 0x42, 0xbc, 0x30, 0xcd, 0x2f, 0xb7, 0x5d, 0xef, 0xf1, 0xa7, 0x17, 0x98, 0x7b, 0x1e, 0xc9, 0xba, 0x4e, 0x43, 0x0c, 0xf0, 0x4e, 0x76, 0xbb, 0x21, 0x96, 0x08};
    std::cout << "origin data size:" << sizeof(or_data) << std::endl;
    for (int j = 0; j < 48; j++)
    {
        printf("%02x ", (uint8_t)(*(or_data + j)));
    }
    printf("\n");

    LDParseData::AES_128_decrypt(or_data, 48);

    std::cout << "aes AES_128_decrypt size:" << sizeof(or_data) << std::endl;
    for (int j = 0; j < 48; j++)
    {
        printf("%02x ", (uint8_t)(*(or_data + j)));
    }
    printf("\n");

    std::string str = (char*)or_data;
    std::cout << str.c_str() << std::endl;

}

#ifdef USE_OPENSSL
void aes_ecb_decrypt(uint8_t *data, int len);

void aes_ecb_encrypt(uint8_t *data, int len) {
    AES_KEY aes_key;
    const uint8_t key[AES_BLOCK_SIZE] = {0x1a, 0x9e, 0x0c, 0x97, 0xe9, 0x22, 0xc8, 0x47, 0xd9, 0x34, 0xf7, 0x81, 0x1e, 0x9c, 0x02, 0x15};
    if(AES_set_encrypt_key(key, 128, &aes_key) < 0 )
    {
        fprintf(stderr, "无效的密钥长度，只支持 128/192/256 位的密钥\n");
        return;
    }
    
    uint8_t out[48] = {0};
    int block_size = 16; // AES block size is always 16 bytes
    for (int i = 0; i < len; i += block_size) {
        AES_ecb_encrypt(data+i, out+i, &aes_key, AES_ENCRYPT);
    }

    for (int j = 0; j < 48; j++)
    {
        printf("0x%02x,", (uint8_t)(*(out+j)));
    }
    printf("\n");

    aes_ecb_decrypt(out, len);
}

void aes_ecb_decrypt(uint8_t *data, int len) {
    AES_KEY aes_key;
    const uint8_t key[AES_BLOCK_SIZE] = {0x0f, 0xa1, 0x10, 0xb8, 0xb7, 0x0f, 0x40, 0x5e, 0x7a, 0x39, 0x9b, 0x16, 0x2d, 0x76, 0x4b, 0xb4, 0x44, 0xe2, 0xa7, 0x89, 0x06, 0x3f, 0x42, 0xbc, 0x30, 0xcd, 0x2f, 0xb7, 0x5d, 0xef, 0xf1, 0xa7, 0x17, 0x98, 0x7b, 0x1e, 0xc9, 0xba, 0x4e, 0x43, 0x0c, 0xf0, 0x4e, 0x76, 0xbb, 0x21, 0x96, 0x08};
    if(AES_set_decrypt_key(key, 128, &aes_key) < 0 )
    {
        fprintf(stderr, "无效的密钥长度，只支持 128/192/256 位的密钥\n");
        return;
    }
    
    uint8_t out[48] = {0};
    int block_size = 16; // AES block size is always 16 bytes
    for (int i = 0; i < len; i += block_size) {
        AES_ecb_encrypt(data+i, out+i, &aes_key, AES_DECRYPT);
    }

    for (int j = 0; j < 48; j++)
    {
        printf("0x%02x,", (uint8_t)(*(out+j)));
    }
    printf("\n");

    std::string str = (char*)out;
    std::cout << str.c_str() << std::endl;
}
#endif

int main()
{
    // uint8_t data[] = {0x55, 0xaa, 0x01, 0x01, 0x01, 0x01, 0x30, 0x13, 0x00, 0x00, 0x0f, 0xa1, 0x10, 0xb8, 0xb7, 0x0f, 0x40, 0x5e, 0x7a, 0x39, 0x9b, 0x16, 0x2d, 0x76, 0x4b, 0xb4, 0x44, 0xe2, 0xa7, 0x89, 0x06, 0x3f, 0x42, 0xbc, 0x30, 0xcd, 0x2f, 0xb7, 0x5d, 0xef, 0xf1, 0xa7, 0x17, 0x98, 0x7b, 0x1e, 0xc9, 0xba, 0x4e, 0x43, 0x0c, 0xf0, 0x4e, 0x76, 0xbb, 0x21, 0x96, 0x08};
    // int data_len = 60;

    // TEST_parse_data(data, data_len);
    // TEST_AES();

    uint8_t send_data[] = {0x55, 0xaa, 0x01, 0x01, 0x01, 0x01, 0x10, 0x0a, 0x00, 0x00, 0xa5, 0x9e, 0x5d, 0x7a, 0xfc, 0xff, 0xcb, 0x02, 0x96, 0x72, 0x3f, 0xd7, 0xce, 0x94, 0x9f, 0x2c, 0x87, 0x9d};
    int send_data_len = 28;

    TEST_parse_data(send_data, send_data_len);

    // std::string sss = "{\"code\":0}";
    // TEST_send_data(sss.c_str(), sss.length());

    return 0;
}