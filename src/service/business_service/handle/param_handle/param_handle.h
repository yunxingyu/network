#pragma once

#include "ld_ctrl_cmd_define.h"
#include "cloud_download_inf.h"
#include <array>

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

#define MAX_VOICE_FILE_NUM 8
extern const std::array<std::string, MAX_VOICE_FILE_NUM> g_music_name;

class ParamHandle
{
public:
    ParamHandle();
    ~ParamHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::ParamSet& data);

    int exec_handle(LDCtrlCmd::VoiceSet& data);

    int exec_handle(LDCtrlCmd::GetAllProperty& data);
private:
    int aws_s3_download_voice(LDCtrlCmd::VoiceSet& data);

    int voice_file_config(int music_package, const std::string& download_file_path);

    void voice_download_progress(int progress);

private:
    int cur_download_voice_progress_    {0};
    std::vector<std::string> voice_file_list_;
    std::mutex voice_mutex_;
};
