#ifndef BARBARIAN_AUDIO_H
#define BARBARIAN_AUDIO_H
#define BARB_AUDIO_DATA_BYTES 50609UL
/* The interrupt owns tail; foreground publishes head after each sample. */
volatile u8 barbPcmHead,barbPcmTail;
u8 barbPcmBuffer[256];
typedef struct {
    u16 position,end,start;
    u8 cache[16],used,count,bits,packed;
    u8 accumulator,slope,up,down,neutral;
    u8 active,priority,loop;
    s8 channel;
} BarbAudioVoice;
static BarbAudioVoice barbAudioVoice[2];
static u8 barbAudioBusy,barbAudioLoaded;
static void BarbarianAudioRefill(void);
static void BarbarianAudioBusWait(void);
static void BarbarianAudioLoad(void);
#endif
