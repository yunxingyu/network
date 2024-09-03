#pragma once

#include "ld_ctrl_cmd_define.h"
#include "cloud_download_inf.h"
#include <array>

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

    int voice_file_config(int music_package);

    void voice_download_progress(int progress);

private:
    std::vector<std::string> voice_file_list_;
    std::atomic<bool> is_downloading_voice_ {false};
};
