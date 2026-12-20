#pragma once
#include "NES/NesCpu.h"
#include "NES/APU/NesApu.h"
#include "NES/NesSoundMixer.h"
struct TestNesConfig {
    bool SwapDutyCycles=false,SilenceTriangleHighFreq=false,DisableNoiseModeFlag=false;
};
class NesConsole {
public:
    NesCpu cpu;NesApu apu;NesSoundMixer mixer;TestNesConfig config;
    NesCpu* GetCpu(){return &cpu;} NesApu* GetApu(){return &apu;}
    NesSoundMixer* GetSoundMixer(){return &mixer;}
    TestNesConfig& GetNesConfig(){return config;}
    uint64_t GetMasterClock(){return cpu.cycles;}
    ConsoleRegion GetRegion(){return ConsoleRegion::Ntsc;}
};
