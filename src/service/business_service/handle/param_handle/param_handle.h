#pragma once

#include "ld_ctrl_cmd_define.h"

class ParamHandle
{
public:
    ParamHandle();
    ~ParamHandle();

    void OnInit();

    int exec_handle(LDCtrlCmd::ParamSet& data);

    int exec_handle(LDCtrlCmd::VoiceSet& data);
private:
    int aws_s3_download_voice(LDCtrlCmd::VoiceSet& data);

    void voice_download_progress(int progress);
};
