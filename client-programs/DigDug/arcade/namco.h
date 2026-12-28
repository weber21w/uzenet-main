#pragma once
#include <stdint.h>
/* 21-bit DDS: 16 fractional bits, five wavetable-index bits. */
#ifndef NAMCO_QUEUE_SLOTS
#define NAMCO_QUEUE_SLOTS 6u
#endif
#ifdef DD_AUDIO_PACKED
#define NAMCO_PACKET_BYTES 13u
#define NAMCO_VOICE_BYTES 4u
#define NAMCO_QUEUE_OFFSET(value) (value)
#else
#define NAMCO_PACKET_BYTES 16u
#define NAMCO_VOICE_BYTES 5u
#define NAMCO_QUEUE_OFFSET(value) ((value)*16u)
#endif
extern volatile uint8_t namco_phase[9],namco_controls[NAMCO_QUEUE_SLOTS*NAMCO_PACKET_BYTES];
extern volatile uint8_t namco_queue_read,namco_queue_write,namco_active_offset,namco_countdown,namco_underruns;
extern uint8_t namco_build_offset;
extern volatile uint8_t namco_last_sample;
void NamcoSetVoice(uint8_t channel,uint32_t native_frequency,uint8_t wave,uint8_t volume);
uint32_t NamcoFrequencyStep(uint32_t native_frequency);
void NamcoFillQueue(void);
