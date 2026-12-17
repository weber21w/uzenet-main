#include "2a03.h"
#include <avr/interrupt.h>
#include <spiram.h>
#include "spi_layout.h"
extern uint16_t MmAudioDataReadWord(uint16_t);

/*
 * Driver-specific 2A03-like register/state layer for the Uzebox inline mixer.
 *
 * This is intentionally not a generic NES APU emulator.  The source sound
 * engine already performs the original low-rate APU register writes.  This
 * file keeps only the hot pulse/triangle/noise state needed by the fixed-cycle
 * HSYNC mixer. Pitch conversion runs in the foreground; the fixed-cycle mixer
 * performs no divisions or register decoding.
 */

volatile u8 ApuLastSample;
volatile u8 ApuStatus;

typedef struct {u8 phase_lo,phase_hi,step_lo,step_hi,amp,duty;} MmApuPulseHot;
volatile MmApuPulseHot mm_apu_pulse_hot[2] __attribute__((used,externally_visible,section(".bss.mm_apu_pulse_hot")));
__asm__(".global ApuPulse1PhaseLo\n.set ApuPulse1PhaseLo,mm_apu_pulse_hot+0");
#define ApuPulse1PhaseLo (mm_apu_pulse_hot[0].phase_lo)
__asm__(".global ApuPulse1PhaseHi\n.set ApuPulse1PhaseHi,mm_apu_pulse_hot+1");
#define ApuPulse1PhaseHi (mm_apu_pulse_hot[0].phase_hi)
__asm__(".global ApuPulse1StepLo\n.set ApuPulse1StepLo,mm_apu_pulse_hot+2");
#define ApuPulse1StepLo (mm_apu_pulse_hot[0].step_lo)
__asm__(".global ApuPulse1StepHi\n.set ApuPulse1StepHi,mm_apu_pulse_hot+3");
#define ApuPulse1StepHi (mm_apu_pulse_hot[0].step_hi)
__asm__(".global ApuPulse1Amp\n.set ApuPulse1Amp,mm_apu_pulse_hot+4");
#define ApuPulse1Amp (mm_apu_pulse_hot[0].amp)
__asm__(".global ApuPulse1DutyLimit\n.set ApuPulse1DutyLimit,mm_apu_pulse_hot+5");
#define ApuPulse1DutyLimit (mm_apu_pulse_hot[0].duty)
__asm__(".global ApuPulse2PhaseLo\n.set ApuPulse2PhaseLo,mm_apu_pulse_hot+6");
#define ApuPulse2PhaseLo (mm_apu_pulse_hot[1].phase_lo)
__asm__(".global ApuPulse2PhaseHi\n.set ApuPulse2PhaseHi,mm_apu_pulse_hot+7");
#define ApuPulse2PhaseHi (mm_apu_pulse_hot[1].phase_hi)
__asm__(".global ApuPulse2StepLo\n.set ApuPulse2StepLo,mm_apu_pulse_hot+8");
#define ApuPulse2StepLo (mm_apu_pulse_hot[1].step_lo)
__asm__(".global ApuPulse2StepHi\n.set ApuPulse2StepHi,mm_apu_pulse_hot+9");
#define ApuPulse2StepHi (mm_apu_pulse_hot[1].step_hi)
__asm__(".global ApuPulse2Amp\n.set ApuPulse2Amp,mm_apu_pulse_hot+10");
#define ApuPulse2Amp (mm_apu_pulse_hot[1].amp)
__asm__(".global ApuPulse2DutyLimit\n.set ApuPulse2DutyLimit,mm_apu_pulse_hot+11");
#define ApuPulse2DutyLimit (mm_apu_pulse_hot[1].duty)

volatile u8 ApuTriPhaseLo;
volatile u8 ApuTriPhaseHi;
volatile u8 ApuTriStepLo;
volatile u8 ApuTriStepHi;
volatile u8 ApuTriAmp;


volatile u16 ApuNoiseLfsr;
volatile u16 ApuNoisePhase;
volatile u16 ApuNoiseStep;
volatile u8 ApuNoiseMode;
volatile u8 ApuNoiseAmp;

volatile u8 ApuNoiseTapMask;

typedef struct {
 u8 control[4]; u16 pulse_timer[2],tri_timer,tri_active_step;
 u8 length[4],env_divider[3],env_decay[3],env_start,linear_counter,linear_reload;
 u8 sweep_control[2],sweep_divider[2],sweep_reload;
 u8 tri_base,tri_gate,noise_base,noise_gate,pitch_dirty;
} AudioApuCold;
static AudioApuCold cold;
#define apu_control cold.control
#define pulse_control apu_control
#define ApuPulse1Ctrl apu_control[0]
#define ApuPulse2Ctrl apu_control[1]
#define ApuTriLinear apu_control[2]
#define ApuNoiseCtrl apu_control[3]
#define pulse_timer cold.pulse_timer
#define ApuPulse1Timer pulse_timer[0]
#define ApuPulse2Timer pulse_timer[1]
#define ApuTriTimer cold.tri_timer
#define ApuTriActiveStep cold.tri_active_step
#define length_counter cold.length
#define envelope_divider cold.env_divider
#define envelope_decay cold.env_decay
#define envelope_start cold.env_start
#define linear_counter cold.linear_counter
#define linear_reload cold.linear_reload
#define sweep_control cold.sweep_control
#define sweep_divider cold.sweep_divider
#define sweep_reload cold.sweep_reload
#define ApuTriBaseAmp cold.tri_base
#define ApuTriGateFrames cold.tri_gate
#define ApuNoiseBaseAmp cold.noise_base
#define ApuNoiseGateFrames cold.noise_gate
typedef char apu_cold_fits[sizeof(AudioApuCold)<=35?1:-1];
static const u8 length_table[32] PROGMEM={
 10,254,20,2,40,4,80,6,160,8,60,10,14,12,26,14,
 12,16,24,18,48,20,96,22,192,24,72,26,16,28,32,30
};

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
#define APU_NOISE_AMP_SHIFT 0
#endif

#ifndef APU_NOISE_GAIN_BONUS
#define APU_NOISE_GAIN_BONUS 0
#endif

#ifndef APU_NOISE_GATE_FRAMES
#define APU_NOISE_GATE_FRAMES 3
#endif


/* Fractional noise clocks per HSYNC, in Q16. Fast rates are clamped just
 * below one clock/sample; slower rates retain their fractional scanline period.
 * round(NES_CPU * 65536 / (APU_SAMPLE_RATE * NTSC_period)). */
static const u16 ApuNoiseStepByPeriod[16] PROGMEM = {
    65535, 65535, 65535, 65535, 65535, 65535, 58241, 46593, 36905, 29350, 19618, 14675, 9783, 7337, 3665, 1833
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

static __attribute__((noinline,noclone)) u16 ApuSweepTarget(u8 channel,u16 timer)
{
    u16 change=timer>>(sweep_control[channel]&7);
    if(sweep_control[channel]&8){
        u16 subtract=change+(channel==0);
        return subtract>timer ? 0 : timer-subtract;
    }
    return timer+change;
}

static inline __attribute__((always_inline)) u8 ApuPulseAmp(u8 channel,u8 ctrl,u16 timer){
    return length_counter[channel] && timer>=8 && ApuSweepTarget(channel,timer)<=0x7ff ?
        ApuScalePulseAmp((ctrl&0x10)?ctrl:envelope_decay[channel]) : 0;
}

static void ApuStoreStepPair(volatile u8 *lo,volatile u8 *hi,u16 step);
static void ApuRefreshHotAmps(void)
{
    ApuPulse1DutyLimit=ApuPulseDutyLimitFromCtrl(ApuPulse1Ctrl);
    ApuPulse2DutyLimit=ApuPulseDutyLimitFromCtrl(ApuPulse2Ctrl);
    for(u8 i=0;i<2;++i)mm_apu_pulse_hot[i].amp=ApuPulseAmp(i,pulse_control[i],pulse_timer[i]);
	/* Timers below 8 are ultrasonic or near Nyquist at our sample cadence.
     * Represent those resting/ultrasonic notes by their centered average. */
	ApuTriBaseAmp = length_counter[2] && linear_counter && ApuTriTimer>=8 ? (u8)APU_TRI_AMP : 0;
	ApuTriAmp = ApuTriBaseAmp;
    u16 tri_step=ApuTriAmp ? ApuTriActiveStep : 0;
    if((u16)(ApuTriStepLo|((u16)ApuTriStepHi<<8))!=tri_step){
        ApuStoreStepPair(&ApuTriStepLo,&ApuTriStepHi,tri_step);
    }
	ApuNoiseBaseAmp = length_counter[3] ?
        ApuScaleNoiseAmp((ApuNoiseCtrl&0x10)?ApuNoiseCtrl:envelope_decay[2]) : 0;
	ApuNoiseAmp = ApuNoiseBaseAmp;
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

static __attribute__((noinline,noclone)) u16 ApuComputeStep(u32 num, u16 timer)
{
	u16 denom;
#ifdef APU_PROFILE_TIMER_CONVERSIONS
    extern unsigned ApuTimerConversions;
    ++ApuTimerConversions;
#endif

	/* NES pulse channels silence timers below 8.  Apply the same guard here so
	 * tiny/invalid timer values do not alias into ultrasonic wraparound steps.
     * Triangle uses zero-period notes as rests. At this output cadence, use
     * their centered average instead of aliasing an ultrasonic oscillator.
	 */
	if(timer < 8u){
		return 0;
	}
	denom = (u16)(timer + 1u);
    /* Both fixed DDS numerators fit19 bits. For every admitted11-bit
       timer, the rounded high word is<=7<divisor and the quotient fits16.
       The shared divider consumes only the remaining low16 dividend bits. */
    register u32 value asm("r22")=num;
    register u16 period asm("r20")=denom;
    asm("movw r18,%A[period]\n\t"
        "lsr r19\n\tror r18\n\t"
        "add %A[value],r18\n\tadc %B[value],r19\n\tadc %C[value],__zero_reg__\n\t"
        "mov r26,%C[value]\n\tsub r27,r27\n\t"
        "movw r24,%A[value]\n\tmovw r22,%A[period]\n\t"
        "call MmDivideWithRemainder"
        : [value] "+r"(value), [period] "+r"(period)
        : : "r18","r19","r26","r27","cc");
    return (u16)value;
}

/* The archive never occupies bank-zero bytes below0x4500. Build exact DDS
 * curves while loading; active updates need only one checked SPI word read. */
void MmAudioPreparePitch(void){
    for(u16 timer=0;timer<2048;++timer){
        SpiRamWriteU16(0,MM_AUDIO_PULSE_PITCH_BASE+timer*2,ApuComputeStep(APU_PULSE_STEP_NUM,timer));
        SpiRamWriteU16(0,MM_AUDIO_TRI_PITCH_BASE+timer*2,ApuComputeStep(APU_TRI_STEP_NUM,timer));
    }
}
static inline __attribute__((always_inline)) u16 ApuTimerToStep(u8 triangle,u16 timer){
    return MmAudioDataReadWord((triangle?MM_AUDIO_TRI_PITCH_BASE:MM_AUDIO_PULSE_PITCH_BASE)+timer*2);
}

static __attribute__((noinline,noclone)) void ApuPulseRefresh(u8 channel){
    u16 step=ApuTimerToStep(0,pulse_timer[channel]);
    volatile MmApuPulseHot *hot=mm_apu_pulse_hot+channel;
    ApuStoreStepPair(&hot->step_lo,&hot->step_hi,step);
}

static void ApuMarkTriPitch(void)
{
    cold.pitch_dirty|=4;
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
    for(u8 quarter=0;quarter<4;++quarter){
        for(u8 i=0,bit=1;i<3;++i,bit<<=1){
            u8 control=apu_control[i==2?3:i];
            if(envelope_start&bit){
                envelope_start&=~bit;envelope_decay[i]=15;
                envelope_divider[i]=control&15;
            }else if(envelope_divider[i]) --envelope_divider[i];
            else {
                envelope_divider[i]=control&15;
                if(envelope_decay[i])--envelope_decay[i];
                else if(control&0x20)envelope_decay[i]=15;
            }
        }
        if(linear_reload)linear_counter=ApuTriLinear&127;
        else if(linear_counter)--linear_counter;
        if(!(ApuTriLinear&128))linear_reload=0;
        if(quarter&1){
            for(u8 i=0;i<4;++i)if(length_counter[i] && !(apu_control[i]&(i==2?128:32)))--length_counter[i];
            for(u8 i=0;i<2;++i){
                u8 s=sweep_control[i],shift=s&7;
                u16 timer=i?ApuPulse2Timer:ApuPulse1Timer;
                if(!sweep_divider[i] && (s&128) && shift && timer>=8){
                    u16 target=ApuSweepTarget(i,timer);
                    if(target<=0x7ff){
                        pulse_timer[i]=target;cold.pitch_dirty|=i+1;
                    }
                }
                if(!sweep_divider[i] || (sweep_reload&(i+1))){
                    sweep_divider[i]=(s>>4)&7;sweep_reload&=~(i+1);
                }else --sweep_divider[i];
            }
        }
    }
    /* Hot gains are committed once after the driver register batch. */
}

void ApuSilence(void)
{
    for(u8 i=0;i<4;++i)length_counter[i]=0;
    linear_counter=linear_reload=envelope_start=0;
	ApuStoreStepPair(&ApuTriStepLo,&ApuTriStepHi,0);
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
    cold.pitch_dirty=7;
    for(u8 i=0;i<3;++i)envelope_divider[i]=envelope_decay[i]=0;
    sweep_control[0]=sweep_control[1]=sweep_divider[0]=sweep_divider[1]=sweep_reload=0;
	ApuPulse1Ctrl = 0;
	ApuPulse2Ctrl = 0;
	ApuTriLinear = 0;
	ApuNoiseCtrl = 0;
	ApuPulse1Timer = 0;
	ApuPulse2Timer = 0;
	ApuTriTimer = 0;
	ApuTriActiveStep = 0;

    for(u8 channel=0;channel<2;++channel){
        for(u8 field=0;field<4;++field){((volatile u8 *)(mm_apu_pulse_hot+channel))[field]=0;}
    }
	ApuTriPhaseLo = 0;
	ApuTriPhaseHi = 0;
	ApuTriStepLo = 0;
	ApuTriStepHi = 0;
    u8 noise_sreg=SREG;cli();
    ApuNoiseLfsr=1;ApuNoisePhase=0;ApuNoiseStep=65535;
    ApuNoiseMode=0;ApuNoiseTapMask=2;
    SREG=noise_sreg;
	ApuSilence();
}

static __attribute__((noinline,noclone)) void ApuPulseLow(u8 channel,u8 val){
    u16 *timer=pulse_timer+channel;
    if((u8)*timer!=val){
        *timer=(*timer&0x0700u)|val;
        cold.pitch_dirty|=channel+1;
    }
}

static __attribute__((noinline,noclone)) void ApuPulseHigh(u8 channel,u8 val){
    u16 *timer=pulse_timer+channel;
    volatile MmApuPulseHot *hot=mm_apu_pulse_hot+channel;
    u16 next=(*timer&255u)|(((u16)val&7u)<<8);
    u8 bit=channel+1;
    if(next!=*timer){*timer=next;cold.pitch_dirty|=bit;}
    if(ApuStatus&bit)length_counter[channel]=pgm_read_byte(length_table+(val>>3));
    envelope_start|=bit;
    u8 status=SREG;cli();hot->phase_lo=hot->phase_hi=0;SREG=status;
}

void ApuWrite(u16 addr, u8 val)
{
	u8 reg;

	if((addr < APU_REG_BASE) || (addr >= (APU_REG_BASE + 0x18u))){
		return;
	}

	reg = (u8)(addr - APU_REG_BASE);
    if(reg<8){
        u8 channel=reg>>2;
        switch(reg&3){
        case 0:pulse_control[channel]=val;break;
        case 1:sweep_control[channel]=val;sweep_reload|=channel+1;break;
        case 2:ApuPulseLow(channel,val);break;
        case 3:ApuPulseHigh(channel,val);break;
        }
    }else switch(reg){
		case 0x08: /* $4008 triangle linear */
			ApuTriLinear = val;
			if((val & 0x7fu) == 0u){
				ApuTriGateFrames = 0;
			}
			break;
		case 0x0a: /* $400a triangle timer lo */
			if((u8)ApuTriTimer!=val){
                ApuTriTimer = (u16)((ApuTriTimer & 0x0700u) | val);
                ApuMarkTriPitch();
            }
			break;
		case 0x0b: /* $400b triangle timer hi / length */
			if(ApuStatus&4)length_counter[2]=pgm_read_byte(length_table+(val>>3));
			linear_reload=1;
			u16 next=(ApuTriTimer&255u)|(((u16)val&7u)<<8);
			/* $400b reloads counters without restarting the triangle waveform. */
			if(next!=ApuTriTimer){ApuTriTimer=next;ApuMarkTriPitch();}
			if(ApuTriGateFrames == 0u && ((ApuTriLinear & 0x7fu) != 0u)){
				ApuTriGateFrames = 2;
			}
			break;
		case 0x0c: /* $400c noise volume */
			ApuNoiseCtrl = val;
			if((val & 0x0fu) == 0u){
				ApuNoiseGateFrames = 0;
			}
			break;
		case 0x0e: /* $400e noise mode/period */
			reg = (u8)(val & 0x0fu);
			ApuNoiseMode = (u8)((val & 0x80u) ? 1u : 0u);
            u16 step=pgm_read_word(ApuNoiseStepByPeriod+reg);
            u8 noise_sreg=SREG;cli();
            ApuNoiseTapMask=ApuNoiseMode?64:2;ApuNoiseStep=step;
            SREG=noise_sreg;
			break;
		case 0x0f: /* $400f noise length / envelope restart */
			if(ApuStatus&8)length_counter[3]=pgm_read_byte(length_table+(val>>3));
			envelope_start|=4;
			(void)val;
			ApuNoiseGateFrames = (u8)APU_NOISE_GATE_FRAMES;
			break;
		case 0x15: /* $4015 enables */
			ApuStatus = val;
			for(u8 i=0;i<4;++i)if(!(val&(1u<<i)))length_counter[i]=0;
			break;
		default:
			break;
	}
	/* Hot gains are committed once after the driver register batch. */
}


void Write2A03TimerPair(u16 low_addr, u8 low_val, u8 high_val)
{
    ApuWrite(low_addr,low_val);
    ApuWrite((u16)(low_addr+1),high_val);
}


void Write2A03(u16 addr, u8 val)
{
	ApuWrite(addr, val);
}

/* Pitch and gains become visible once per native register batch. */
void MmApuCommit(void){
    if(cold.pitch_dirty&1)ApuPulseRefresh(0);
    if(cold.pitch_dirty&2)ApuPulseRefresh(1);
    if(cold.pitch_dirty&4)ApuTriActiveStep=ApuTimerToStep(1,ApuTriTimer);
    cold.pitch_dirty=0;ApuRefreshHotAmps();
}
