#pragma once
class NesCpu { public: uint64_t cycles=0;uint64_t GetCycleCount(){return cycles;} void SetIrqSource(IRQSource){} void ClearIrqSource(IRQSource){} };
