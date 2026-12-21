#pragma once
#include <stdint.h>
#include <avr/io.h>

#define PCM_CH0	0
#define PCM_CH1	1

void	init_sound();		//called once at boot before enabling audio
void	update_sound();		//handles HSYNC audio update
void	process_music();	//handles VSYNC channel volume fading

void	SetVolume(uint8_t chan, uint8_t vol);		//get channel 8bit volume
uint8_t	GetVolume(uint8_t chan);			//set channel 8bit volume(safe anytime)

void	FadePCM(int8_t speed, uint8_t target, uint8_t chan);		//sets a per frame fade(-out or +in) on a channel

void OncePCM(uint8_t pos_bank, uint16_t pos_addr, uint8_t end_bank, uint16_t end_addr, uint8_t chan, uint8_t vol);//must end with 2 0x80 samples to loop on
void LoopPCM(uint8_t pos_bank, uint16_t pos_addr, uint8_t start_bank, uint16_t start_addr, uint8_t end_bank, uint16_t end_addr, uint8_t chan, uint8_t vol);

void SetMasterVolume(uint8_t vol);			//set volume on both channels(watch for clipping, consider halving...)
void TriggerFx(uint8_t patch, uint8_t vol, uint8_t retrig);
void StartSong(uint8_t song);