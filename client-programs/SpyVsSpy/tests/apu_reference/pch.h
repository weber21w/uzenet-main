#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <array>
#include <iostream>
enum class AudioChannel { Square1, Square2, Triangle, Noise };
enum class ConsoleRegion { Auto, Ntsc, Pal, Dendy };
enum class IRQSource { FrameCounter };
enum class MemoryOperation { Write };
struct ApuLengthCounterState { uint8_t Counter,ReloadValue;bool Halt; };
struct ApuFrameCounterState { bool IrqEnabled,FiveStepMode;uint8_t SequencePosition; };
