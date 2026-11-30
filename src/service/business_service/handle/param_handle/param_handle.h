#pragma once

#include "ld_ctrl_cmd_define.h"
#include "cloud_download_inf.h"
#include "shm_cfg.h"
#include <array>

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

#define MAX_VOICE_FILE_NUM 8
extern const std::array<std::string, MAX_VOICE_FILE_NUM> g_music_name;


bool ReadNlohmannJson(const std::string& file_path, nlohmann::json& json_data);
bool WriteNlohmannJson(const std::string& file_path, const nlohmann::json& json_data);


class ParamHandle
{
public:
    ParamHandle();
    ~ParamHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::ParamSet& data);

    int exec_handle(LDCtrlCmd::NestParamSet& data);

    int exec_handle(LDCtrlCmd::VoiceSet& data);

    int exec_handle(LDCtrlCmd::GetAllProperty& data);

    int exec_handle(LDCtrlCmd::DeviceConfig& data);

    int exec_handle(LDCtrlCmd::NetConfig& data);

    int exec_handle(LDCtrlCmd::CtlRtkBaseSet& data);
    int exec_handle(LDCtrlCmd::ReqRtkBaseInfo& data);
    int exec_handle(LDCtrlCmd::SyncPosition& data);
    int exec_handle(LDCtrlCmd::SetOpenLightInfo& data);
    int exec_handle(LDCtrlCmd::ReqMpDataList& data);
    int exec_handle(LDCtrlCmd::UploadMpDataFile& data);
private:
    int aws_s3_download_voice(LDCtrlCmd::VoiceSet& data);

    int voice_file_config(const std::string& download_music_name);

    void voice_download_progress(int progress);

    // 语音包版本比较。 相同返回true
    bool VoiceVerCompare(LDCtrlCmd::VoiceSet& newdata);

    // 更改配置文件用的。成功返回true
    bool SwitchVoice(LDCtrlCmd::VoiceSet& newdata); 

private:
    int cur_download_voice_progress_    {0};
    std::vector<std::string> voice_file_list_;
    std::mutex voice_mutex_;
    ShmCfg mp_cfg_;
};
