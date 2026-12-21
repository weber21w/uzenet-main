#include "2a03.h"
#include <avr/interrupt.h>

/*
 * Driver-specific 2A03-like register/state layer for the Uzebox inline mixer.
 *
 * This is intentionally not a generic NES APU emulator.  The source sound
 * engine already performs the original low-rate APU register writes.  This
 * file keeps only the hot pulse/triangle/noise state needed by the fixed-cycle
 * HSYNC mixer.  It avoids a full $4000-$4017 register mirror and avoids
 * 32-bit divisions in the target build.
 */

volatile u8 ApuLastSample;
volatile u8 ApuStatus;

volatile u8 ApuPulse1PhaseLo;
volatile u8 ApuPulse1PhaseHi;
volatile u8 ApuPulse1StepLo;
volatile u8 ApuPulse1StepHi;
volatile u8 ApuPulse1Amp;
volatile u8 ApuPulse1DutyLimit;

volatile u8 ApuPulse2PhaseLo;
volatile u8 ApuPulse2PhaseHi;
volatile u8 ApuPulse2StepLo;
volatile u8 ApuPulse2StepHi;
volatile u8 ApuPulse2Amp;
volatile u8 ApuPulse2DutyLimit;

volatile u8 ApuTriPhaseLo;
volatile u8 ApuTriPhaseHi;
volatile u8 ApuTriStepLo;
volatile u8 ApuTriStepHi;
volatile u8 ApuTriAmp;
volatile u8 ApuTriBaseAmp;
volatile u8 ApuTriGateFrames;

volatile u16 ApuNoiseLfsr;
volatile u16 ApuNoiseDivider;
volatile u16 ApuNoiseReload;
volatile u8 ApuNoiseMode;
volatile u8 ApuNoiseAmp;
volatile u8 ApuNoiseBaseAmp;
volatile u8 ApuNoiseGateFrames;
volatile u8 ApuNoiseDivider8;
volatile u8 ApuNoiseReload8;

static u8 ApuPulse1Ctrl;
static u8 ApuPulse2Ctrl;
static u8 ApuTriLinear;
static u8 ApuNoiseCtrl;

static u16 ApuPulse1Timer;
static u16 ApuPulse2Timer;
static u16 ApuTriTimer;

/*
 * 16-bit DDS phase-step numerators for one output sample per NTSC HSYNC:
 *
 *   pulse_freq    = NES_CPU / (16 * (timer + 1))
 *   triangle_freq = NES_CPU / (32 * (timer + 1))
 *   dds_step      = round(freq * 65536 / APU_SAMPLE_RATE)
 *
 * Keep these as literals to avoid 32-bit preprocessor overflow on avr-gcc 5.x.
 * With the default HSYNC sample cadence they are:
 *   round(NES_CPU * 65536 / (16 * 15734)) = 465928
 *   round(NES_CPU * 65536 / (32 * 15734)) = 232964
 */
#define APU_PULSE_STEP_NUM 465928UL
#define APU_TRI_STEP_NUM   232964UL

#ifndef APU_PULSE_AMP_SHIFT
#define APU_PULSE_AMP_SHIFT 1
#endif

#ifndef APU_TRI_AMP
#define APU_TRI_AMP 0x0c
#endif

#ifndef APU_TRI_GATE_RELEASE_FRAMES
#define APU_TRI_GATE_RELEASE_FRAMES 1
#endif

#ifndef APU_NOISE_AMP_SHIFT
#define APU_NOISE_AMP_SHIFT 2
#endif

#ifndef APU_NOISE_GAIN_BONUS
#define APU_NOISE_GAIN_BONUS 0
#endif

#ifndef APU_NOISE_GATE_FRAMES
#define APU_NOISE_GATE_FRAMES 3
#endif


/*
 * NES noise periods converted to output-sample divider counts for one
 * Uzebox HSYNC-rate sample per line.  The real 2A03 timer clocks the 15-bit
 * noise LFSR every N CPU cycles.  We cannot afford multiple LFSR clocks per
 * HSYNC in the hot mixer, so rates faster than the audio sample cadence are
 * clamped to one update per sample; slower rates wait this many samples.
 *
 * NTSC periods: 4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068
 * samples/clock ~= period / (1789773 / 15734).
 */
static const u8 ApuNoiseReloadByPeriod[] PROGMEM = {
	1, 1, 1, 1, 1, 1, 1, 1,
	2, 2, 3, 4, 7, 9, 18, 36
};

static u8 ApuPulseDutyLimitFromCtrl(u8 ctrl)
{
	switch((u8)(ctrl & 0xc0u)){
		case 0x00:
			return 0x20;
		case 0x40:
			return 0x40;
		case 0x80:
			return 0x80;
		default:
			return 0xc0;
	}
}

static u8 ApuScalePulseAmp(u8 ctrl)
{
	u8 amp;
	amp = (u8)(ctrl & 0x0fu);
#if APU_PULSE_AMP_SHIFT > 0
	amp = (u8)(amp << APU_PULSE_AMP_SHIFT);
#endif
	return amp;
}

static u8 ApuScaleNoiseAmp(u8 ctrl)
{
	u8 amp;
	amp = (u8)(ctrl & 0x0fu);

#if APU_NOISE_AMP_SHIFT > 0
	amp = (u8)(amp >> APU_NOISE_AMP_SHIFT);
#endif
	return amp;
}

static void ApuRefreshHotAmps(void)
{
	ApuPulse1DutyLimit = ApuPulseDutyLimitFromCtrl(ApuPulse1Ctrl);
	ApuPulse2DutyLimit = ApuPulseDutyLimitFromCtrl(ApuPulse2Ctrl);
	ApuPulse1Amp = (ApuStatus & 0x01u) ? ApuScalePulseAmp(ApuPulse1Ctrl) : 0;
	ApuPulse2Amp = (ApuStatus & 0x02u) ? ApuScalePulseAmp(ApuPulse2Ctrl) : 0;
	ApuTriBaseAmp = ((ApuStatus & 0x04u) && ((ApuTriLinear & 0x7fu) != 0u)) ? (u8)APU_TRI_AMP : 0;
	ApuTriAmp = (ApuTriGateFrames != 0u) ? ApuTriBaseAmp : 0;
	ApuNoiseBaseAmp = (ApuStatus & 0x08u) ? ApuScaleNoiseAmp(ApuNoiseCtrl) : 0;
	ApuNoiseAmp = (ApuNoiseGateFrames != 0u) ? ApuNoiseBaseAmp : 0;
}


static void ApuStoreStepPair(volatile u8 *lo, volatile u8 *hi, u16 step)
{
	u8 sreg;

	sreg = SREG;
	cli();
	*lo = (u8)step;
	*hi = (u8)(step >> 8);
	SREG = sreg;
}

static void ApuStoreStepPairAndResetPhase(volatile u8 *step_lo, volatile u8 *step_hi, volatile u8 *phase_lo, volatile u8 *phase_hi, u16 step)
{
	u8 sreg;

	sreg = SREG;
	cli();
	*step_lo = (u8)step;
	*step_hi = (u8)(step >> 8);
	*phase_lo = 0;
	*phase_hi = 0;
	SREG = sreg;
}

static u16 ApuTimerToStep(u32 num, u16 timer)
{
	u16 denom;

	/* NES pulse channels silence timers below 8.  Apply the same guard here so
	 * tiny/invalid timer values do not alias into ultrasonic wraparound steps.
	 * Triangle does not have the same hardware mute rule, but the source music
	 * timers are safely above this range; sharing the guard avoids bad test/SFX
	 * register writes becoming loud artifacts.
	 */
	if(timer < 8u){
		return 0;
	}
	denom = (u16)(timer + 1u);
	return (u16)((num + ((u32)denom >> 1)) / (u32)denom);
}

static void ApuRefreshPulse1StepFromTimer(void)
{
	u16 step = ApuTimerToStep(APU_PULSE_STEP_NUM, ApuPulse1Timer);
	ApuStoreStepPair(&ApuPulse1StepLo, &ApuPulse1StepHi, step);
}

static void ApuRefreshPulse2StepFromTimer(void)
{
	u16 step = ApuTimerToStep(APU_PULSE_STEP_NUM, ApuPulse2Timer);
	ApuStoreStepPair(&ApuPulse2StepLo, &ApuPulse2StepHi, step);
}

static void ApuRefreshTriStepFromTimer(void)
{
	u16 step = ApuTimerToStep(APU_TRI_STEP_NUM, ApuTriTimer);
	ApuStoreStepPair(&ApuTriStepLo, &ApuTriStepHi, step);
}

/*
 * Pitch is now driven exclusively by final APU timer-register writes.  Older
 * passes also installed phase steps from driver note offsets before writing the
 * emulated $4002/$4003/$4006/$4007/$400a/$400b registers.  That was redundant
 * at best and could hide mistakes in the timer-write path.
 */

void ApuSetTriangleGate(u8 frames)
{
	ApuTriGateFrames = frames;
	ApuTriAmp = (frames != 0u) ? ApuTriBaseAmp : 0;
}

void ApuFrameTick(void)
{
	if(ApuTriGateFrames != 0u){
		if(ApuTriGateFrames <= (u8)APU_TRI_GATE_RELEASE_FRAMES){
			ApuTriGateFrames = 0;
			ApuTriAmp = 0;
		}else{
			ApuTriGateFrames--;
			ApuTriAmp = ApuTriBaseAmp;
		}
	}
	if(ApuNoiseGateFrames != 0u){
		ApuNoiseGateFrames--;
		ApuNoiseAmp = (ApuNoiseGateFrames != 0u) ? ApuNoiseBaseAmp : 0;
	}
}

#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
void ApuSilence(void)
{
	ApuLastSample = 0x80;
	ApuStatus = 0;
	ApuPulse1Amp = 0;
	ApuPulse2Amp = 0;
	ApuPulse1DutyLimit = 0x80;
	ApuPulse2DutyLimit = 0x80;
	ApuTriAmp = 0;
	ApuTriBaseAmp = 0;
	ApuTriGateFrames = 0;
	ApuNoiseAmp = 0;
	ApuNoiseBaseAmp = 0;
	ApuNoiseGateFrames = 0;
}


void ApuReset(void)
{
	ApuPulse1Ctrl = 0;
	ApuPulse2Ctrl = 0;
	ApuTriLinear = 0;
	ApuNoiseCtrl = 0;
	ApuPulse1Timer = 0;
	ApuPulse2Timer = 0;
	ApuTriTimer = 0;

	ApuPulse1PhaseLo = 0;
	ApuPulse1PhaseHi = 0;
	ApuPulse1StepLo = 0;
	ApuPulse1StepHi = 0;
	ApuPulse2PhaseLo = 0;
	ApuPulse2PhaseHi = 0;
	ApuPulse2StepLo = 0;
	ApuPulse2StepHi = 0;
	ApuTriPhaseLo = 0;
	ApuTriPhaseHi = 0;
	ApuTriStepLo = 0;
	ApuTriStepHi = 0;
	ApuNoiseLfsr = 1;
	ApuNoiseDivider = 1;
	ApuNoiseReload = 1;
	ApuNoiseMode = 0;
	ApuNoiseDivider8 = 1;
	ApuNoiseReload8 = 1;
	ApuSilence();
}
#endif

void ApuWrite(u16 addr, u8 val)
{
	u8 reg;

	if((addr < APU_REG_BASE) || (addr >= (APU_REG_BASE + 0x18u))){
		return;
	}

	reg = (u8)(addr - APU_REG_BASE);
	switch(reg){
		case 0x00: /* $4000 pulse 1 control */
			ApuPulse1Ctrl = val;
			ApuRefreshHotAmps();
			break;
		case 0x02: /* $4002 pulse 1 timer lo */
			ApuPulse1Timer = (u16)((ApuPulse1Timer & 0x0700u) | val);
			ApuRefreshPulse1StepFromTimer();
			break;
		case 0x03: /* $4003 pulse 1 timer hi / length */
			ApuPulse1Timer = (u16)((ApuPulse1Timer & 0x00ffu) | (((u16)val & 0x07u) << 8));
			ApuStoreStepPairAndResetPhase(&ApuPulse1StepLo, &ApuPulse1StepHi, &ApuPulse1PhaseLo, &ApuPulse1PhaseHi, ApuTimerToStep(APU_PULSE_STEP_NUM, ApuPulse1Timer));
			break;
		case 0x04: /* $4004 pulse 2 control */
			ApuPulse2Ctrl = val;
			ApuRefreshHotAmps();
			break;
		case 0x06: /* $4006 pulse 2 timer lo */
			ApuPulse2Timer = (u16)((ApuPulse2Timer & 0x0700u) | val);
			ApuRefreshPulse2StepFromTimer();
			break;
		case 0x07: /* $4007 pulse 2 timer hi / length */
			ApuPulse2Timer = (u16)((ApuPulse2Timer & 0x00ffu) | (((u16)val & 0x07u) << 8));
			ApuStoreStepPairAndResetPhase(&ApuPulse2StepLo, &ApuPulse2StepHi, &ApuPulse2PhaseLo, &ApuPulse2PhaseHi, ApuTimerToStep(APU_PULSE_STEP_NUM, ApuPulse2Timer));
			break;
		case 0x08: /* $4008 triangle linear */
			ApuTriLinear = val;
			if((val & 0x7fu) == 0u){
				ApuTriGateFrames = 0;
			}
			ApuRefreshHotAmps();
			break;
		case 0x0a: /* $400a triangle timer lo */
			ApuTriTimer = (u16)((ApuTriTimer & 0x0700u) | val);
			ApuRefreshTriStepFromTimer();
			break;
		case 0x0b: /* $400b triangle timer hi / length */
			ApuTriTimer = (u16)((ApuTriTimer & 0x00ffu) | (((u16)val & 0x07u) << 8));
			ApuStoreStepPairAndResetPhase(&ApuTriStepLo, &ApuTriStepHi, &ApuTriPhaseLo, &ApuTriPhaseHi, ApuTimerToStep(APU_TRI_STEP_NUM, ApuTriTimer));
			if(ApuTriGateFrames == 0u && ((ApuTriLinear & 0x7fu) != 0u)){
				ApuTriGateFrames = 2;
			}
			ApuRefreshHotAmps();
			break;
		case 0x0c: /* $400c noise volume */
			ApuNoiseCtrl = val;
			if((val & 0x0fu) == 0u){
				ApuNoiseGateFrames = 0;
			}
			ApuRefreshHotAmps();
			break;
		case 0x0e: /* $400e noise mode/period */
			reg = (u8)(val & 0x0fu);
			ApuNoiseMode = (u8)((val & 0x80u) ? 1u : 0u);
			ApuNoiseReload8 = pgm_read_byte(&ApuNoiseReloadByPeriod[reg]);
			ApuNoiseReload = ApuNoiseReload8;
			if(ApuNoiseDivider8 == 0u || ApuNoiseDivider8 > ApuNoiseReload8){
				ApuNoiseDivider8 = ApuNoiseReload8;
			}
			break;
		case 0x0f: /* $400f noise length / envelope restart */
			(void)val;
			ApuNoiseDivider = ApuNoiseReload;
			ApuNoiseDivider8 = ApuNoiseReload8;
			ApuNoiseGateFrames = (u8)APU_NOISE_GATE_FRAMES;
			ApuRefreshHotAmps();
			break;
		case 0x15: /* $4015 enables */
			ApuStatus = val;
			ApuRefreshHotAmps();
			break;
		default:
			break;
	}

}


void Write2A03TimerPair(u16 low_addr, u8 low_val, u8 high_val)
{
	u8 reg;
	u16 timer;

	if((low_addr < APU_REG_BASE) || (low_addr >= (APU_REG_BASE + 0x18u))){
		return;
	}

	reg = (u8)(low_addr - APU_REG_BASE);
	switch(reg){
		case 0x02: /* $4002/$4003 pulse 1 timer pair */
			ApuPulse1Timer = (u16)(((u16)low_val) | (((u16)high_val & 0x07u) << 8));
			timer = ApuTimerToStep(APU_PULSE_STEP_NUM, ApuPulse1Timer);
			ApuStoreStepPairAndResetPhase(&ApuPulse1StepLo, &ApuPulse1StepHi, &ApuPulse1PhaseLo, &ApuPulse1PhaseHi, timer);
			break;
		case 0x06: /* $4006/$4007 pulse 2 timer pair */
			ApuPulse2Timer = (u16)(((u16)low_val) | (((u16)high_val & 0x07u) << 8));
			timer = ApuTimerToStep(APU_PULSE_STEP_NUM, ApuPulse2Timer);
			ApuStoreStepPairAndResetPhase(&ApuPulse2StepLo, &ApuPulse2StepHi, &ApuPulse2PhaseLo, &ApuPulse2PhaseHi, timer);
			break;
		case 0x0a: /* $400a/$400b triangle timer pair */
			ApuTriTimer = (u16)(((u16)low_val) | (((u16)high_val & 0x07u) << 8));
			timer = ApuTimerToStep(APU_TRI_STEP_NUM, ApuTriTimer);
			ApuStoreStepPairAndResetPhase(&ApuTriStepLo, &ApuTriStepHi, &ApuTriPhaseLo, &ApuTriPhaseHi, timer);
			if(ApuTriGateFrames == 0u && ((ApuTriLinear & 0x7fu) != 0u)){
				ApuTriGateFrames = 2;
			}
			ApuRefreshHotAmps();
			break;
		default:
			ApuWrite(low_addr, low_val);
			ApuWrite((u16)(low_addr + 1u), high_val);
			break;
	}
}

void Write2A03(u16 addr, u8 val)
{
	ApuWrite(addr, val);
}
