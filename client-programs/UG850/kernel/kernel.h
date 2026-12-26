/*
 *  Uzebox(tm) kernel build options
 *  Copyright (C) 2008-2009 Alec Bourque
 *  
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 * 
 * Uzebox is a reserved trade mark
*/

#ifndef __KERNEL_H_
#define __KERNEL_H_

	#include "defines.h"

	typedef uint8_t u8;
	typedef int8_t s8;
	typedef uint16_t u16;
	typedef int16_t s16;
	typedef uint32_t u32;
	typedef int32_t s32;


	/*
	* Kernel data structures
	*/

	struct MixerWaveChannelStruct
	{
		unsigned char volume;
		unsigned int  step;
		unsigned char positionFrac;
		const char *position;
	};

	struct MixerNoiseChannelStruct
	{
		unsigned char volume;
		unsigned char params;
		unsigned int  barrel;
		unsigned char divider;
		unsigned char reserved;
	};

	// Common six-byte channel layout used by the inline mixer.
	struct MixerChannelStruct
	{
		unsigned char volume;
		unsigned int step;
		unsigned const char structAlignment[3];
	};

	struct SubChannelsStruct
	{
		struct MixerWaveChannelStruct wave[WAVE_CHANNELS];
		struct MixerNoiseChannelStruct noise;
	};

	struct MixerStruct
	{
		union Channels{
			struct MixerChannelStruct all[CHANNELS];
			struct SubChannelsStruct type;	
		}channels;

	};

	extern void SetMixerNoiseParams(unsigned char params);
	extern void SetMixerWave(unsigned char channel,unsigned char patch);
	extern void SetMixerNote(unsigned char channel,unsigned char note);//,int volume);
	extern void SetMixerVolume(unsigned char channel,unsigned char volume);

	typedef void (*PatchCommand)(unsigned char channel, char value);
	typedef void (*VsyncCallBackFunc)(void);

	struct TrackStruct
	{
#ifndef NO_CHANNEL_ALLOC
		bool allocated;				//true=used by music player, false=voice can be controlled by main program
#endif
		unsigned char priority;			//0=lowest
		unsigned char note;

		unsigned char tremoloPos;
		unsigned char tremoloLevel;
		unsigned char tremoloRate;

#ifndef NO_MIDI_EXPRESSION
		unsigned char expressionVol;
#endif
#ifndef NO_MIDI_VOLUME
		unsigned char trackVol;
#endif
		unsigned char noteVol;
		unsigned char envelopeVol;		//(0-255)
		char envelopeStep;				//signed, amount of envelope change each frame +127/-128
		bool patchPlaying;
		unsigned char patchNo;
		unsigned char fxPatchNo;
		unsigned char patchNextDeltaTime;
		unsigned char patchCurrDeltaTime;
		unsigned char patchPlayingTime;	//used by fx to steal oldest voice
#ifndef NO_PATCH_WAVE_STATE
		unsigned char patchWave;		//0-7
#endif
#ifndef NO_PC_NOTE_HOLD
		bool patchEnvelopeHold;
#endif
		const char *patchCommandStreamPos;

	};


#if SOUND_MIXER == MIXER_TYPE_VSYNC
	extern unsigned char mix_buf[];
	extern volatile unsigned char *mix_pos;
	extern volatile unsigned char mix_bank;
#endif
	extern unsigned char tr4_barrel_lo;
	extern unsigned char tr4_barrel_hi;
	extern unsigned char tr4_params;
	
	extern struct MixerStruct mixer;					//low level sound mixer
	extern struct TrackStruct tracks[CHANNELS];			//music player tracks
	extern void ProcessMusic(void);

#if UART
	extern volatile unsigned char uart_rx_buf[UART_RX_BUFFER_SIZE];
	extern volatile unsigned char uart_rx_head;
	extern volatile unsigned char uart_rx_tail;
	extern volatile unsigned char uart_tx_buf[UART_TX_BUFFER_SIZE];
	extern volatile unsigned char uart_tx_head;
	extern volatile unsigned char uart_tx_tail;
#endif

	struct PatchStruct{
		unsigned char type;
#if MIXER_CHAN4_TYPE == 0 && defined(NO_PCM_PATCHES)
		const char *cmdStream;
#else
		const char *pcmData;
		const char *cmdStream;
		unsigned int loopStart;
		unsigned int loopEnd;
#endif
	};

#ifndef NO_BOOT_COLOR_ADJUST
	extern void SetColorBurstOffset(unsigned char offset);
#endif
	void ProcessMouseMovement(void);
	void ProcessFading();






	//EEPROM Kernel structs
	#define EEPROM_HEADER_VER 1
	struct EepromHeaderStruct
	{
		//special identifier/magic number to determine if the EEPROM 
		//contains kernel recognizable data
		unsigned int signature;
		
		//version of this EEPROM data structure
		unsigned char version;

		//size of allocated blocks in bytes (should be 32)
		unsigned char blockSize;  

		//size of this header in blocks (should be 2)
		unsigned char headerSize;

		//identifies the harware type. Uzebox, Fuzebox,etc. Do we need that?
		unsigned char hardwareVersion;

		//identifies the harware revision. Do we need that?
		unsigned char hardwareRevision;

		/*
		Hardware features on board
		b15:b12 Reserved  
		b11     AD725 power control
		b10     PS2 Mouse
		b9      PS2 Keyboard
		b8      Ethernet
		b7      MIDI OUT
		b6      MIDI IN
		b5      SD Card Interface
		b4      Status LED
		b3      Soft Power switch 
		b2:b0   Joystick type: 0=SNES, 1=NES, 2-7=Reserved
		*/
		unsigned int features;

		//Even more features -- for future use
		unsigned int featuresExt;

		//MAC adress for the Ethernet interface
		unsigned char macAdress[6];		

		//Composite Color Correction 
		//0=none
		//1=shorten line 	
		unsigned char colorCorrectionType;	

		//used by the bootloader to know the currently flashed game
		unsigned long currentGameCrc32;

		//Bootloader flags:
		//b0: Boot method: 0=Bootloader starts on reset (default) , 1=Current game starts on reset (hold any key to enter bootloader)
		//b1-b7: reserved		
		unsigned char bootloaderFlags; 

		//for future expansion
		unsigned char reserved[9];			
	};

	struct EepromBlockStruct{
		//some unique block ID assigned by ?. If 0xffff, block is free.
		unsigned int id;
		
		//application specific data
		//cast to your own types
		unsigned char data[30];		
	};

#endif
