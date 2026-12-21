#include "output.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(p))
#endif
volatile uint16_t sms_phase[3], sms_step[3], sms_noise_phase, sms_noise_step, sms_lfsr=0x8000;
volatile uint8_t sms_amp[3], sms_noise_amp, sms_white, sms_last=128, sms_out_of_range;
volatile uint8_t sms_audio_ticks;
static uint8_t reset_noise;
static volatile uint8_t pending_ready, pending_amp[4], pending_white, pending_reset, pending_unsupported;
static volatile uint16_t pending_step[4];
static const uint8_t gain[16] PROGMEM={31,25,20,16,12,10,8,6,5,4,3,2,2,2,1,0};
void sms_audio_write(SmsPsg *p,uint8_t value) {
    sms_psg_write(p,value);
    if(p->latch==6) reset_noise=1;
}
void sms_audio_commit(const SmsPsg *p) {
    uint8_t i, amp[4], unsupported=0;
    uint16_t step[4], noise_period;
    for(i=0;i<3;++i) {
        amp[i]=pgm_read_byte(gain+p->attenuation[i]);
        /* Measured game traces don't use audible dividers below 13. */
        if(amp[i] && p->period[i]<8) unsupported=1;
        /* 253 synthesis HSYNCs / 262 output slots per field; EQ holds the
         * preceding sample, as in the Zelda3 custom mixer. Compensate pitch. */
        step[i]=p->period[i]>=8 ? (482494UL+p->period[i]/2)/p->period[i] : 0;
    }
    amp[3]=pgm_read_byte(gain+p->attenuation[3]);
    noise_period=(p->noise&3)==3 ? p->period[2] : (16U<<(p->noise&3));
    /* SFX 90/94/9A use tone-2-clocked WHITE noise with dividers 0..7.
     * Approximate those rates by one LFSR clock per sample. Their broadband
     * texture matters here; reproducing all ultrasonic transitions does not.
     * Do not apply that shortcut to periodic noise, which carries pitch. */
    if(noise_period<8) {
        if(p->noise&4) step[3]=65535;
        else { step[3]=0; if(amp[3]) unsupported=1; }
    } else step[3]=(482494UL+noise_period/2)/noise_period;
    /* Never mask video interrupts. Publish the complete block with one byte;
     * process_music installs it in the kernel's VSYNC callback. */
    pending_ready=0;
    for(i=0;i<4;++i) { pending_step[i]=step[i]; pending_amp[i]=amp[i]; }
    pending_white=(p->noise&4) ? 1 : 0;
    if(reset_noise) pending_reset=1;
    pending_unsupported=unsupported;
    pending_ready=1;
    reset_noise=0;
}
void sms_audio_vsync(void) {
    uint8_t i;
    ++sms_audio_ticks;
    if(!pending_ready) return;
    for(i=0;i<3;++i) { sms_step[i]=pending_step[i]; sms_amp[i]=pending_amp[i]; }
    sms_noise_step=pending_step[3]; sms_noise_amp=pending_amp[3]; sms_white=pending_white;
    if(pending_reset) sms_lfsr=0x8000;
    sms_out_of_range=pending_unsupported;
    pending_reset=0;
    pending_ready=0;
}
