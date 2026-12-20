#pragma once
#include "../apu_control_reference/pch.h"
struct ApuNoiseState {
    bool Enabled;ApuEnvelopeState Envelope;ApuLengthCounterState LengthCounter;double Frequency;bool ModeFlag;
    uint8_t OutputVolume;uint16_t Period,Timer,ShiftRegister;
};
