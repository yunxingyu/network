#include "rtk_manager.h"
#include "data_common.h"
#include "file_utils.h"
#include "ld_log.h"

void RtkManager::OnInit() {}

bool RtkManager::BuildRtkFilePacket(const uint8_t *data, int data_len, uint64_t rtk_id) {
    std::scoped_lock lock(rtk_mutex_);
    std::vector<SatelliteRawInfo> satellite_info((SatelliteRawInfo *)data, (SatelliteRawInfo *)data + data_len / sizeof(SatelliteRawInfo));

    if (static_cast<int>(satellite_info.size() * sizeof(SatelliteRawInfo)) != data_len) {
        LOGE("satellite_info size error");
        return false;
    }

    if (FileUtils::FileExist(RTK_FILE_DIR) == false) {
        if (FileUtils::CreateFileDirectory(RTK_FILE_DIR) == false) {
            LOGE("create rtk file dir failed");
            return false;
        }
    }

    LdBleRtkProtocolHead rtk_head;
    rtk_head.header_len      = sizeof(rtk_head);
    rtk_head.version         = RTK_PROTOCOL_VERSION;
    rtk_head.satellite_count = satellite_info.size();
    rtk_head.total_size      = sizeof(rtk_head) + satellite_info.size() * sizeof(SatelliteRawInfo);
    rtk_head.rtk_id          = rtk_id;

    std::vector<uint8_t> exten_buffer;
    exten_buffer.resize(rtk_head.total_size);
    memcpy(exten_buffer.data(), &rtk_head, sizeof(rtk_head));
    memcpy(exten_buffer.data() + sizeof(rtk_head), (uint8_t *)satellite_info.data(), satellite_info.size() * sizeof(SatelliteRawInfo));

    LOGD("rtk_head param:header_len[%d],version[%d],satellite_count[%d],total_size[%d],rtk_id[%d]", 
        rtk_head.header_len,rtk_head.version,rtk_head.satellite_count,rtk_head.total_size,rtk_head.rtk_id);

    if (FileUtils::WriteBinaryFile(RTK_BASE_INFO_FILE_PATH, exten_buffer.data(), static_cast<int32_t>(exten_buffer.size())) == static_cast<int32_t>(exten_buffer.size())) {
        LOGW("rtk %s save success", RTK_BASE_INFO_FILE_PATH);

        std::string command = std::string("cd ") + RTK_FILE_DIR + " && tar -zcvf rtk.tar.gz rtk_base_info.bin";
        int ret = system(command.c_str());
        LOGD("command:%s ret:%d", command.c_str(), ret);
        if (ret == 0) {
            return true;
        }
    }

    return false;
}