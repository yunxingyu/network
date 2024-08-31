#include "ld_ble_parse_data.h"
#include <iostream>
#include <stdio.h>


void TEST_ONE_PACK_BLE_DATA()
{
    std::string data = "{\"pin_code\":0}";

    LDBleHeader ld_header;
    ld_header.pack_cmd = (uint8_t)0x02;
    ld_header.pack_type = (uint8_t)0x01;
    ld_header.pack_total = 1;
    ld_header.pack_id = 1;

    LDBleSendPackage pack_data;
    LDParseData::pack_one_data(ld_header, data.c_str(), 0, data.length(), pack_data);

    std::cout << "pack data size:" << pack_data.data_len << std::endl;

    char* data_char = pack_data.data;
    for (int i = 0; i < pack_data.data_len; i++)
    {
        printf("%02x ", (uint8_t)(*(data_char + i)));
    }
    printf("\n");

    LDBleSubPackage ble_package;
    std::string err_msg;
    if(!LDParseData::parse_ble_data((uint8_t*)pack_data.data, pack_data.data_len, ble_package, err_msg)){
        std::cout << "parse ble data failed: " << err_msg<< std::endl;
    }
}

void TEST_PACK_BLE_DATA()
{
    std::string data = "{\"pin_code\":0}";
    int data_len = data.length();

    printf("pack data: ");
    const char* origin_char = data.c_str();
    for (int j = 0; j < data_len; j++)
    {
        printf("%02x ", (uint8_t)(*(origin_char + j)));
    }
    printf("\n");

    std::vector<LDBleSendPackage> data_vec;
    if(!LDParseData::pack_total_data(data.c_str(), data_len, uint8_t(0x01), data_vec)){
        std::cout << "pack total data failed" << std::endl;
    }

    for(auto &pack_data : data_vec){
        
        printf("pack data: ");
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
    uint8_t or_data[] = {0x7b, 0x22, 0x70, 0x69, 0x6e, 0x5f, 0x63, 0x6f, 0x64, 0x65, 0x22, 0x3a, 0x30, 0x7d, 0x00, 0x00};
    LDParseData::AES_128_encrypt(or_data, 16);

    std::cout << "aes data size:" << sizeof(or_data) << std::endl;
    for (int i = 0; i < 16; i++)
    {
        printf("%02x ", (uint8_t)(*(or_data + i)));
    }
    printf("\n");

    LDParseData::AES_128_decrypt(or_data, 16);

    std::cout << "aes data size:" << sizeof(or_data) << std::endl;
    for (int j = 0; j < 16; j++)
    {
        printf("%02x ", (uint8_t)(*(or_data + j)));
    }
    printf("\n");

}

int main()
{
    TEST_PACK_BLE_DATA();
    // TEST_AES();

    return 0;
}