#pragma once

#include <uzebox.h>
#include <avr/pgmspace.h>

#ifndef APU_MIXER_ENABLE
#define APU_MIXER_ENABLE 0
#endif

#ifndef APU_SAMPLE_RATE
/* Uzebox NTSC HSYNC audio cadence, rounded. */
#define APU_SAMPLE_RATE 15734UL
#endif

#ifndef APU_CPU_HZ
/* NTSC NES CPU/APU clock. */
#define APU_CPU_HZ 1789773UL
#endif

#define APU_REG_BASE 0x4000u

extern volatile u8 ApuLastSample;
extern volatile u8 ApuStatus;

extern volatile u8 ApuPulse1PhaseLo;
extern volatile u8 ApuPulse1PhaseHi;
extern volatile u8 ApuPulse1StepLo;
extern volatile u8 ApuPulse1StepHi;
extern volatile u8 ApuPulse1Amp;
extern volatile u8 ApuPulse1DutyLimit;

extern volatile u8 ApuPulse2PhaseLo;
extern volatile u8 ApuPulse2PhaseHi;
extern volatile u8 ApuPulse2StepLo;
extern volatile u8 ApuPulse2StepHi;
extern volatile u8 ApuPulse2Amp;
extern volatile u8 ApuPulse2DutyLimit;

extern volatile u8 ApuTriPhaseLo;
extern volatile u8 ApuTriPhaseHi;
extern volatile u8 ApuTriStepLo;
extern volatile u8 ApuTriStepHi;
extern volatile u8 ApuTriAmp;
extern volatile u8 ApuTriBaseAmp;
extern volatile u8 ApuTriGateFrames;

extern volatile u16 ApuNoiseLfsr;
extern volatile u16 ApuNoisePhase;
extern volatile u16 ApuNoiseStep;
extern volatile u8 ApuNoiseMode;
extern volatile u8 ApuNoiseAmp;
extern volatile u8 ApuNoiseBaseAmp;
extern volatile u8 ApuNoiseGateFrames;
extern volatile u8 ApuNoiseTapMask;

void ApuReset(void);
void ApuSilence(void);
void ApuFrameTick(void);
void ApuSetTriangleGate(u8 frames);
void ApuWrite(u16 addr, u8 val);

/* Strong target-side sink used by the sound driver when this module is linked. */
void Write2A03(u16 addr, u8 val);
void Write2A03TimerPair(u16 low_addr, u8 low_val, u8 high_val);
