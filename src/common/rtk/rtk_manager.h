#pragma once

#include <string>
#include <mutex>
#include <cstdint>
#include <vector>
#include <nlohmann/json.hpp>

#define RTK_MANAGER_OBJ RtkManager::Instance()

#pragma pack(push, 1)

#define RTK_PROTOCOL_VERSION        1   // RTK协议版本号

typedef struct {
    uint8_t header_len;      // 头部长度 sizeof(LdBleRtkProtocolHead)
    uint8_t version;         // 协议版本号
    uint8_t satellite_count; // 卫星数量
    uint16_t total_size;     // 文件大小
    uint64_t rtk_id;         // RTK ID
} LdBleRtkProtocolHead;

#define RTK_FILE_DIR                      "/userdata/mp_data/rtk/"                  // RTK文件目录
#define RTK_TAR_FILE_PATH                 "/userdata/mp_data/rtk/rtk.tar.gz"        // RTK文件压缩包路径
#define RTK_BASE_INFO_FILE_PATH           "/userdata/mp_data/rtk/rtk_base_info.bin"  // RTK基站信息文件路径

#pragma pack(pop)

class RtkManager {
private:
    RtkManager() {}

public:
    static RtkManager* Instance()
    {
        static RtkManager instance;
        return &instance;
    }

    ~RtkManager() {}

    void OnInit();

    /**
     * @brief 打包RTK文件
     * 
     * @param data 数据
     * @param data_len 数据长度
     * @param rtk_tar_time 时间戳
     * @return true 成功
     * @return false 失败
     */
    bool BuildRtkFilePacket(const uint8_t *data, int data_len, uint64_t rtk_id);

private:

private:
    std::mutex rtk_mutex_;
};