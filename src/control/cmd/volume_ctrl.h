#pragma once

#include <iostream>

struct VolumeCtrlData
{
    int volume;
};

class VolumeCtrl
{
private:
    /* data */
public:
    VolumeCtrl(/* args */);
    ~VolumeCtrl() {};

    int ExecCtrl(VolumeCtrlData data);

};


