#pragma once
enum class FrameType;
class NesConsole;
class NesApu {
public:
    unsigned quarters=0,halves=0;
    void SetNeedToRun(){} void Run(){} void FrameCounterTick(FrameType);
    static ConsoleRegion GetApuRegion(NesConsole*){return ConsoleRegion::Ntsc;}
};
