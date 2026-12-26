/*
 *  Uzebox Kernel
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
 *  Uzebox is a reserved trade mark
*/

#include <stdbool.h>
#include <avr/io.h>
#include <stdlib.h>
#include <avr/pgmspace.h>
#include "uzebox.h"
#ifdef EXTERNAL_MUSIC
#include "../musicstream.h"
#endif

#define CONTROLER_VOL 7
#define CONTROLER_EXPRESSION 11
#define CONTROLER_TREMOLO 92
#define CONTROLER_TREMOLO_RATE 100


#define DEFAULT_WAVE		7
#define DEFAULT_PATCH		0
#define DEFAULT_TRACK_VOL	0xff
#define DEFAULT_EXPRESSION_VOL 0xff

#define MIDI_NULL 0xfd

#ifdef EXTERNAL_MUSIC
typedef u16 SongPtr;
#else
typedef const char *SongPtr;
#endif
#ifndef ONE_BYTE_MUSIC_DELTAS
unsigned int ReadVarLen(SongPtr *pos);
#endif
void SetTriggerCommonValues(struct TrackStruct *track, u8 volume, u8 note);


#ifndef NO_RAM_PATCH
unsigned char ramPatch[1];
unsigned char ramPatchPtr;
#endif

extern unsigned char waves[];

struct TrackStruct tracks[CHANNELS];

//player vars



bool playSong=false;
#ifdef ONE_BYTE_MUSIC_DELTAS
unsigned char nextDeltaTime;
unsigned char currDeltaTime;
#else
int nextDeltaTime;
int currDeltaTime;
#endif
#ifndef NO_MIDI_RUNNING_STATUS
unsigned char lastStatus;
#endif
SongPtr songPos;
#ifndef EXTERNAL_MUSIC
SongPtr songStart;
#endif
SongPtr loopStart;
unsigned char masterVolume;

//Used instead of a constant so GCC does not unroll small loops.
//There's a bug that ignores -fno-unroll-loops



/*
* Command 00: Set envelope speed per frame +127/-128, 0=no enveloppe
*/
void PatchCommand00(unsigned char track, char param){
	tracks[track].envelopeStep=param;
}
/*
* Command 01: Set noise channel params
*/
void PatchCommand01(unsigned char track, char param){

	mixer.channels.type.noise.params=param;
}
/*
* Command 02: Set wave
*/
void PatchCommand02(unsigned char track, char param){
	SetMixerWave(track,param);
}
#ifndef NO_PC_NOTE_UP
/* Command 03: Note up * param */
void PatchCommand03(unsigned char track, char param){
	tracks[track].note+=param;
	SetMixerNote(track,tracks[track].note);
}
#endif
#ifndef NO_PC_NOTE_DOWN
/* Command 04: Note down * param */
void PatchCommand04(unsigned char track, char param){
	tracks[track].note-=param;
	SetMixerNote(track,tracks[track].note);
}
#endif
/*
* Command 05: End of note/fx
*/
void PatchCommand05(unsigned char track, char param){
	tracks[track].patchPlaying=false;
	tracks[track].priority=0;
}

#ifndef NO_PC_NOTE_HOLD
/* Command 06: Note hold */
void PatchCommand06(unsigned char track, char param){
	tracks[track].patchEnvelopeHold=true;
}
#endif

/*
* Command 07: Set envelope volume
*/

void PatchCommand07(unsigned char track, char param){
	tracks[track].envelopeVol=param;
}

/*
* Command 08: Set Note/Pitch
*/

void PatchCommand08(unsigned char track, char param){
	SetMixerNote(track,param);
	tracks[track].note=param;
}

/*
* Command 09: Set tremolo level
*/

void PatchCommand09(unsigned char track, char param){
	tracks[track].tremoloLevel=param;
}

/*
* Command 10: Set tremolo rate
*/
void PatchCommand10(unsigned char track, char param){
	tracks[track].tremoloRate=param;
}


const PatchCommand patchCommands[] PROGMEM ={
	&PatchCommand00,&PatchCommand01,&PatchCommand02,
#ifdef NO_PC_NOTE_UP
	0,
#else
	&PatchCommand03,
#endif
#ifdef NO_PC_NOTE_DOWN
	0,
#else
	&PatchCommand04,
#endif
	&PatchCommand05,
#ifdef NO_PC_NOTE_HOLD
	0,
#else
	&PatchCommand06,
#endif
	&PatchCommand07,&PatchCommand08,&PatchCommand09,&PatchCommand10
};



//const char **patchPointers; //data in PROGMEM

const struct PatchStruct *patchPointers;

//void InitMusicPlayer(const char *patchPointersParam[]){
void InitMusicPlayer(const struct PatchStruct *patchPointersParam){


	//patchPointers=(const char **)patchPointersParam;
	patchPointers=patchPointersParam;

	masterVolume=DEFAULT_MASTER_VOL;

#if MIDI_IN == ENABLED
	//midi_rx_buf_start=0;
	//midi_rx_buf_end=0;
	UartInitRxBuffer();
	lastMidiInStatus=0;
#endif

	playSong=false;

	//initialize default channels patches
	for(unsigned char t=0;t<CHANNELS;t++){
#ifndef NO_CHANNEL_ALLOC
		tracks[t].allocated=true;
#endif
		tracks[t].noteVol=0;
#ifndef NO_MIDI_EXPRESSION
		tracks[t].expressionVol=DEFAULT_EXPRESSION_VOL;
#endif
#ifndef NO_MIDI_VOLUME
		tracks[t].trackVol=DEFAULT_TRACK_VOL;
#endif
		tracks[t].patchNo=DEFAULT_PATCH;
		tracks[t].priority=0;
		tracks[t].tremoloRate=24; //~6hz
	}

	//tracks[0].tremoloRate=24;
	//tracks[0].tremoloLevel=80;
}

static inline u8 SongReadPos(SongPtr *pos){
#ifdef EXTERNAL_MUSIC
	return MusicStreamReadByte((*pos)++);
#else
	return pgm_read_byte((*pos)++);
#endif
}

#ifdef EXTERNAL_MUSIC
void StartSong(u16 songOffset){
#else
void StartSong(const char *midiSong){
#endif
	for(unsigned char t=0;t<CHANNELS;t++){
		tracks[t].priority=0;
	}

#ifdef EXTERNAL_MUSIC
	if(!MusicStreamReady()){
		playSong=false;
		return;
	}
	songPos=songOffset+1U; // skip this song's first delta-time
	loopStart=songPos;
#else
	songPos=midiSong+1; //skip first delta-time
	songStart=midiSong+1;//skip first delta-time
	loopStart=midiSong+1;
#endif
	nextDeltaTime=0;
	currDeltaTime=0;
#ifndef NO_MIDI_RUNNING_STATUS
	lastStatus=0;
#endif
	playSong=true;
}

void RestartSong(){
#ifdef EXTERNAL_MUSIC
	StartSong(STAGE_SONG_OFFSET);
#else
	StartSong(songStart);
#endif
}


void StopSong(){
	//fade out all channels
	for(u8 i=0;i<CHANNELS;i++){
		if(tracks[i].envelopeStep>=0) tracks[i].envelopeStep=-6;
	}

	playSong=false;
}


void ResumeSong(){
	playSong=true;
}

#if MIDI_IN == ENABLED

	unsigned char ReadUART(){

		if(UartUnreadCount()!=0){
			received++;
			return UartReadChar();
		}else{
			return MIDI_NULL; //equivalent no NULL
		}
	}

#endif

//static char wait=0;

void ProcessMusic(void){
    unsigned char c1,c2,channel,tmp;
    int vol;
    unsigned int uVol,tVol;

    // Process patch envelopes.
    for(unsigned char track=0;track<CHANNELS;track++){
        vol=tracks[track].envelopeVol+tracks[track].envelopeStep;
        if(vol<0){
            vol=0;
        }else if(vol>0xff){
            vol=0xff;
        }
        tracks[track].envelopeVol=vol;
    }

    // Process stage-music events from SPI RAM.
    if(playSong){
        while(currDeltaTime==nextDeltaTime){
            c1=SongReadPos(&songPos);

            if(c1==0xff){
                c1=SongReadPos(&songPos);
                if(c1==0x2f){
                    playSong=false;
                    break;
                }else if(c1==0x06){
                    c1=SongReadPos(&songPos); // marker length (current stream: 1)
                    c2=SongReadPos(&songPos);
                    if(c2=='S'){
                        loopStart=songPos;
                    }else if(c2=='E'){
                        songPos=loopStart;
                    }
                }
            }else{
#ifndef NO_MIDI_RUNNING_STATUS
                if(c1&0x80)
                    lastStatus=c1;
#endif
                channel=c1&0x0f;

                switch(c1&0xf0){
                    case 0x90: // note-on
                        c1=SongReadPos(&songPos);
                        c2=SongReadPos(&songPos)<<1;
#ifndef NO_CHANNEL_ALLOC
                        if(tracks[channel].allocated==true)
#endif
                            TriggerNote(channel,tracks[channel].patchNo,c1,c2);
                        break;

                    case 0xb0: // controller
                        c1=SongReadPos(&songPos);
                        c2=SongReadPos(&songPos);
#ifndef NO_MIDI_VOLUME
                        if(c1==CONTROLER_VOL){
                            tracks[channel].trackVol=c2<<1;
                        }else
#endif
#ifndef NO_MIDI_EXPRESSION
                        if(c1==CONTROLER_EXPRESSION){
                            tracks[channel].expressionVol=c2<<1;
                        }else
#endif
#ifndef NO_MIDI_TREMOLO_LEVEL
                        if(c1==CONTROLER_TREMOLO){
                            tracks[channel].tremoloLevel=c2<<1;
                        }else
#endif
                        if(c1==CONTROLER_TREMOLO_RATE){
                            tracks[channel].tremoloRate=c2<<1;
                        }
                        break;

                    case 0xc0: // program change
                        tracks[channel].patchNo=SongReadPos(&songPos);
                        break;

#ifndef NO_MIDI_RUNNING_STATUS
                    default:
                        channel=lastStatus&0x0f;
                        switch(lastStatus&0xf0){
                            case 0x90:
                                c2=SongReadPos(&songPos)<<1;
#ifndef NO_CHANNEL_ALLOC
                                if(tracks[channel].allocated==true)
#endif
                                    TriggerNote(channel,tracks[channel].patchNo,c1,c2);
                                break;
                            case 0xb0:
                                c2=SongReadPos(&songPos);
#ifndef NO_MIDI_VOLUME
                                if(c1==CONTROLER_VOL){
                                    tracks[channel].trackVol=c2<<1;
                                }else
#endif
#ifndef NO_MIDI_EXPRESSION
                                if(c1==CONTROLER_EXPRESSION){
                                    tracks[channel].expressionVol=c2<<1;
                                }else
#endif
#ifndef NO_MIDI_TREMOLO_LEVEL
                                if(c1==CONTROLER_TREMOLO){
                                    tracks[channel].tremoloLevel=c2<<1;
                                }else
#endif
                                if(c1==CONTROLER_TREMOLO_RATE){
                                    tracks[channel].tremoloRate=c2<<1;
                                }
                                break;
                            case 0xc0:
                                tracks[channel].patchNo=c1;
                                break;
                        }
                        break;
#endif
                }
            }

#ifdef ONE_BYTE_MUSIC_DELTAS
            nextDeltaTime=SongReadPos(&songPos);
#else
            nextDeltaTime=ReadVarLen(&songPos);
#endif
            currDeltaTime=0;
        }
        currDeltaTime++;
    }

    // Process patch command streams and final per-channel volume.
    for(unsigned char track=0;track<CHANNELS;track++){
#ifndef NO_PC_NOTE_HOLD
        if(tracks[track].patchEnvelopeHold==false){
#endif
            if(tracks[track].patchCommandStreamPos!=NULL &&
               tracks[track].patchCurrDeltaTime>=tracks[track].patchNextDeltaTime){
                while(tracks[track].patchCurrDeltaTime==tracks[track].patchNextDeltaTime){
#ifndef NO_RAM_PATCH
                    if(tracks[track].patchNo==127){
                        c1=*(tracks[track].patchCommandStreamPos++);
                        if(c1==PATCH_END){
                            tracks[track].priority=0;
                            tracks[track].patchCommandStreamPos=NULL;
                            break;
                        }
                        c2=*(tracks[track].patchCommandStreamPos++);
                        (patchCommands[c1])(track,c2);
                        tracks[track].patchNextDeltaTime=*(tracks[track].patchCommandStreamPos++);
                    }else
#endif
                    {
                        c1=pgm_read_byte(tracks[track].patchCommandStreamPos++);
                        if(c1==PATCH_END){
                            tracks[track].priority=0;
                            tracks[track].patchCommandStreamPos=NULL;
                            break;
                        }
                        c2=pgm_read_byte(tracks[track].patchCommandStreamPos++);
                        ((PatchCommand)pgm_read_word(&patchCommands[c1]))(track,c2);
                        tracks[track].patchNextDeltaTime=pgm_read_byte(tracks[track].patchCommandStreamPos++);
                    }
                    tracks[track].patchCurrDeltaTime=0;
                }
            }
            tracks[track].patchCurrDeltaTime++;
#ifndef NO_PC_NOTE_HOLD
        }
#endif

        if(tracks[track].patchPlaying){
            if(tracks[track].patchPlayingTime<0xff)
                tracks[track].patchPlayingTime++;

            if(tracks[track].noteVol!=0 && tracks[track].envelopeVol!=0
#ifndef NO_MIDI_VOLUME
               && tracks[track].trackVol!=0
#endif
               && masterVolume!=0){
                uVol=tracks[track].noteVol;
#ifndef NO_MIDI_VOLUME
                uVol=(uVol*tracks[track].trackVol)+0x100;
                uVol>>=8;
#endif
                uVol=(uVol*tracks[track].envelopeVol)+0x100;
                uVol>>=8;
#ifndef NO_MIDI_EXPRESSION
                uVol=(uVol*tracks[track].expressionVol)+0x100;
                uVol>>=8;
#endif
                uVol=(uVol*masterVolume)+0x100;
                uVol>>=8;

                if(tracks[track].tremoloLevel>0){
                    tmp=pgm_read_byte(&(waves[tracks[track].tremoloPos]));
                    tmp-=128;
                    tVol=(tracks[track].tremoloLevel*tmp)+0x100;
                    tVol>>=8;
                    uVol=(uVol*(0xff-tVol))+0x100;
                    uVol>>=8;
                }
            }else{
                uVol=0;
            }
            tracks[track].tremoloPos+=tracks[track].tremoloRate;
        }else{
            uVol=0;
        }
        mixer.channels.all[track].volume=(uVol&0xff);
    }
}

#ifndef ONE_BYTE_MUSIC_DELTAS
unsigned int ReadVarLen(SongPtr *pos)
{
    unsigned int value;
    unsigned char c;

    if ( (value = SongReadPos(pos)) & 0x80 )
    {
       value &= 0x7F;
       do
       {
         value = (value << 7) + ((c = SongReadPos(pos)) & 0x7F);
       } while (c & 0x80);
    }

    return value;
}
#endif

/* Trigger a sound effect.
 * Method allocates the channel based on priority.
 * Retrig: if this fx if already playing on a track, reuse same track.
 */
void TriggerFx(unsigned char patch,unsigned char volume,bool retrig){
    unsigned char channel;
    const char *pos=(const char*)pgm_read_word(&(patchPointers[patch].cmdStream));
    unsigned char type=(unsigned char)pgm_read_byte(&(patchPointers[patch].type));

    // Noise FX use channel 3. Melodic FX steal channel 1 or 2, never lead channel 0.
    if(type==1 || type==2){
        channel=3;
    }else if(tracks[1].priority==0 ||
             (tracks[1].fxPatchNo==patch && tracks[1].priority>0 && retrig==true)){
        channel=1;
    }else if(tracks[2].priority==0 ||
             (tracks[2].fxPatchNo==patch && tracks[2].priority>0 && retrig==true)){
        channel=2;
    }else if(tracks[1].patchPlayingTime>tracks[2].patchPlayingTime){
        channel=1;
    }else{
        channel=2;
    }

    tracks[channel].patchNextDeltaTime=pgm_read_byte(pos++);
    tracks[channel].patchCommandStreamPos=pos;
    tracks[channel].fxPatchNo=patch;
    tracks[channel].priority=1;
    SetTriggerCommonValues(&tracks[channel],volume,80);

#if MIXER_CHAN4_TYPE == 0
    if(channel==3){
        mixer.channels.type.noise.barrel=0x0101;
        mixer.channels.type.noise.params=1;
    }else{
        SetMixerNote(channel,tracks[channel].note);
#ifdef NO_PATCH_WAVE_STATE
        SetMixerWave(channel,0);
#else
        SetMixerWave(channel,tracks[channel].patchWave);
#endif
    }
#else
    if(channel==3){
        mixer.channels.type.wave[3].positionFrac=0;
        const char *pcm=(const char*)pgm_read_word(&(patchPointers[patch].pcmData));
        mixer.channels.type.wave[3].position=pcm;
        mixer.channels.type.wave[3].loopStart=pcm+pgm_read_word(&(patchPointers[patch].loopStart));
        mixer.channels.type.wave[3].loopEnd=pcm+pgm_read_word(&(patchPointers[patch].loopEnd));
    }else{
#ifdef NO_PATCH_WAVE_STATE
        SetMixerWave(channel,0);
#else
        SetMixerWave(channel,tracks[channel].patchWave);
#endif
    }
    SetMixerNote(channel,tracks[channel].note);
#endif
}

void TriggerNote(unsigned char channel,unsigned char patch,unsigned char note,unsigned char volume){
    if(!tracks[channel].patchPlaying || tracks[channel].priority==0){
        if(volume==0){
#ifndef NO_PC_NOTE_HOLD
            tracks[channel].patchEnvelopeHold=false;
#endif
            if(tracks[channel].envelopeStep==0)
                tracks[channel].noteVol=0;
            return;
        }

#if MIXER_CHAN4_TYPE == 0
        if(channel==3){
            patch=note;
            mixer.channels.type.noise.barrel=0x0101;
            mixer.channels.type.noise.params=1;
        }else{
            SetMixerWave(channel,0);
            SetMixerNote(channel,note);
        }
#else
        if(channel==3){
            mixer.channels.type.wave[3].positionFrac=0;
            const char *pcm=(const char*)pgm_read_word(&(patchPointers[patch].pcmData));
            mixer.channels.type.wave[3].position=pcm;
            mixer.channels.type.wave[3].loopStart=pcm+pgm_read_word(&(patchPointers[patch].loopStart));
            mixer.channels.type.wave[3].loopEnd=pcm+pgm_read_word(&(patchPointers[patch].loopEnd));
        }else{
            SetMixerWave(channel,0);
        }
        SetMixerNote(channel,note);
#endif

#ifndef NO_RAM_PATCH
        if(patch==127){
            unsigned char *rpos=ramPatch;
            tracks[channel].patchNextDeltaTime=*(rpos++);
            tracks[channel].patchCommandStreamPos=(char*)rpos;
        }else
#endif
        {
            const char *pos=(const char*)pgm_read_word(&(patchPointers[patch].cmdStream));
            if(pos==NULL){
                tracks[channel].patchCommandStreamPos=NULL;
            }else{
                tracks[channel].patchNextDeltaTime=pgm_read_byte(pos++);
                tracks[channel].patchCommandStreamPos=pos;
            }
        }

        tracks[channel].patchNo=patch;
        tracks[channel].priority=0;
        SetTriggerCommonValues(&tracks[channel],volume,note);
    }
}

void SetTriggerCommonValues(struct TrackStruct *track,u8 volume,u8 note){
    track->patchCurrDeltaTime=0;
    track->envelopeStep=0;
    track->envelopeVol=0xff;
    track->noteVol=volume;
#ifndef NO_PC_NOTE_HOLD
    track->patchEnvelopeHold=false;
#endif
    track->patchPlayingTime=0;
    track->patchPlaying=true;
#ifndef NO_PATCH_WAVE_STATE
    track->patchWave=0;
#endif
    track->tremoloLevel=0;
#ifndef NO_MIDI_EXPRESSION
    track->expressionVol=DEFAULT_EXPRESSION_VOL;
#endif
    track->note=note;
}


void SetMasterVolume(unsigned char vol){
	masterVolume=vol;
}

//Called each frame 
/*
void DisplayMixStats(char phase,char line){

	unsigned char total;

	if(phase==0){
		total=6-line;
	}else if(phase==1){
		total=6+(6-line);
	}else if(phase==2){
		total=12+(6-line);
	}else{
		total=18+(252-line);
	}

//	PrintHexByte(27,1,total);

}
*/

