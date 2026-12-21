#pragma once
#include <stdint.h>
/* Renderer-independent oscillator backend. Call setters from the main loop.
 * A future music/register frontend owns length, envelope and sweep clocks.
 * mono; Uzebox PWM has no stereo output. Frequency fields are GB's 11-bit N.
 */
void GbAudioReset(void);
void GbPulse(uint8_t channel, uint16_t frequency, uint8_t duty, uint8_t volume);
void GbWave(uint16_t frequency, uint8_t level, const uint8_t packed[16]);
void GbWaveGain(uint16_t frequency,uint8_t level,const uint8_t packed[16],uint8_t gain);
void GbNoise(uint8_t polynomial, uint8_t volume);
void GbNoiseUpdate(uint8_t polynomial,uint8_t volume,uint8_t trigger);
void GbWaveTrigger(void);
extern volatile uint8_t GbLastSample;
