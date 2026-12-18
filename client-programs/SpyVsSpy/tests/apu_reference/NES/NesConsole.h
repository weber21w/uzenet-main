#pragma once
#include "NES/NesCpu.h"
#include "NES/APU/NesApu.h"
class NesConsole { public: NesCpu cpu;NesApu apu;NesCpu* GetCpu(){return &cpu;}NesApu* GetApu(){return &apu;}uint64_t GetMasterClock(){return cpu.cycles;}ConsoleRegion GetRegion(){return ConsoleRegion::Ntsc;} };
