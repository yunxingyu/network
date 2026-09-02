/**
 * @file dev_model_state_sink.cpp
 * @brief DevModelStateSink 实现：解析状态 JSON 后直写物模型 remote_stream_state。
 */

#include "dev_model_state_sink.h"

#include "dev_model_status.h"
#include "ld_log.h"

namespace remote_stream {

    void DevModelStateSink::OnStateReport(const std::string &json) {
        try {
            nlohmann::json j = nlohmann::json::parse(json);
            DevModelStatus::remote_stream_state = j;
            LOGD("remote_stream_state: %s", j.dump().c_str());
        } catch (const nlohmann::json::parse_error &e) {
            LOGE("DevModelStateSink JSON parse error: %s", e.what());
        }
    }

} // namespace remote_stream
