#pragma once
#include "../apu_reference/pch.h"
#define __forceinline inline
struct ApuEnvelopeState { bool ConstantVolume;uint8_t Counter;int8_t Divider;bool Loop,StartFlag;uint8_t Volume; };
struct ApuSquareState {
    uint8_t Duty,DutyPosition;bool Enabled;ApuEnvelopeState Envelope;
    double Frequency;ApuLengthCounterState LengthCounter;uint8_t OutputVolume;
    uint16_t Period,Timer;bool SweepEnabled,SweepNegate;uint8_t SweepPeriod,SweepShift;
};
struct ApuTriangleState {
    bool Enabled;double Frequency;ApuLengthCounterState LengthCounter;
    uint8_t OutputVolume;uint16_t Period,Timer;
    uint8_t SequencePosition,LinearCounterReload,LinearCounter;bool LinearReloadFlag;
};
