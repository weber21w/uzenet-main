#!/usr/bin/env python3
"""Validate bank bounds and run the actual MIDI FX allocator on a host grid."""
from pathlib import Path
import json, re, subprocess, tempfile
R=Path(__file__).resolve().parents[1]
core=(R/'kernel/uzeboxSoundEngineCore.s').read_text()
assert '#include "data/steptable.inc"' in core
assert 'midi_steptable' not in core
assert (R/'kernel/data/steptable.inc').read_bytes()==(R/'tools/audio_review/legacy_steptable.inc').read_bytes()
fit=json.loads((R/'tools/audio_review/fit.json').read_text())
wave_count=len(fit['waves'])
assert wave_count==25
for intro,pages in ((False,24),(True,25)):
    source=subprocess.check_output(['avr-gcc','-E','-P','-x','assembler-with-cpp',
        '-DMB_ALT_RHYTHM_WAVE=22',*(['-DMEGABOMBER_INTRO=1']if intro else[]),
        str(R/'data/midi_waves.inc')],text=True)
    bank=bytes(int(v,16)for v in re.findall(r'0x([0-9a-fA-F]{2})',source))
    assert len(bank)==pages*256
    expected=[list(w)for w in fit['waves'][:pages]]
    if not intro:
        expected[22]=fit['alternate_rhythm_wave']['samples']
        expected[23]=fit['hurry_voice_wave']['samples']
    assert bank==bytes(v&255 for page in expected for v in page)
text=(R/'data/patches.inc').read_text().replace('MB_ALT_RHYTHM_WAVE','16')
commands={'PC_ENV_SPEED','PC_NOISE_PARAMS','PC_WAVE','PC_NOTE_CUT','PC_ENV_VOL','PC_PITCH','PC_SLIDE','PC_SLIDE_SPEED'}
ends={}; types=[]
for p,body in re.findall(r'const char patch(\d+)\[\]\s+PROGMEM\s*=\s*\{(.*?)\};',text,re.S):
    tokens=[v.strip() for v in body.replace('\n','').split(',') if v.strip()]
    i=0; t=0; terminated=False
    while i+1<len(tokens):
        delta=int(tokens[i]); cmd=tokens[i+1]; i+=2; t+=delta
        assert 0<=delta<=255
        if cmd=='PATCH_END': terminated=True; break
        assert cmd in commands
        v=int(tokens[i]); i+=1
        if cmd=='PC_WAVE': assert 0<=v<wave_count
        elif cmd=='PC_PITCH': assert 0<=v<128
        elif cmd=='PC_ENV_SPEED': assert -128<=v<=127
        elif cmd=='PC_SLIDE': assert -127<=v<=127
        elif cmd=='PC_SLIDE_SPEED': assert 1<=v<=255
        else: assert 0<=v<=255
    assert terminated and 1<=t<=255
    ends[int(p)]=t
assert len(ends)==59
fit=json.loads((R/'tools/audio_review/fit.json').read_text())
assert fit['patch_aliases']=={'58':57,'59':57,'60':57}
for p in ('58','59','60'):
    assert fit['patches'][p]==fit['patches']['57']
    assert fit['patch_waves'][p]==fit['patch_waves']['57']
assert text.count('{0,patch57,1}')==4
for p,(typ,events,end) in fit['patches'].items():
    assert 0<=fit['patch_waves'][p]<wave_count
    if typ==2: assert not any(cmd in ('PC_WAVE','PC_NOISE_PARAMS') for _,cmd,_ in events), p
death=fit['patches']['11']
attack=[value for frame,command,value in death[1] if frame<10 and command=='PC_PITCH']
assert max(abs(b-a) for a,b in zip(attack,attack[1:]))<=3, 'death attack has an octave tracking error'
mapping=(R/'midi_sfx.h').read_text().split('PROGMEM={',1)[1].split('}',1)[0]
assert len([int(n) for n in re.findall(r'\d+',mapping)])==17
logic=(R/'logic.h').read_text()
assert logic.count('EX_SFX(MB_SFX_KICK);')==2
assert 'EX_SFX_NR((u8)(MB_SFX_EXPLODE1+(prand()%3u)))' in logic
assert 'TriggerFx(THROW_BOMB_FX,255,true)' in logic
source=(R/'kernel/uzeboxSoundEngine.c').read_text()
allocator=source[source.index('void TriggerFx('):source.index('void TriggerNote(')]
trigger_note=source[source.index('void TriggerNote('):source.index('void SetTriggerCommonValues(struct TrackStruct *track,u8')]
wave_command=source[source.index('void __attribute__((section(".text.MidiPatchWave")))'):source.index('#ifndef NO_PC_NOTE_UP')]
resume=source[source.index('static void ResumeChannel5Music'):source.index('#endif',source.index('static void ResumeChannel5Music'))]
harness=r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
typedef uint8_t u8; typedef uint16_t u16;
#define CHANNELS 5
#define SOUND_CHANNEL_5_ENABLE 1
#define MIXER_CHAN4_TYPE 0
#define NO_PATCH_WAVE_STATE
#define NO_RAM_PATCH
#define NO_PC_NOTE_HOLD
#define pgm_read_byte(p) (*(const u8 *)(p))
#define pgm_read_word(p) (*(const uintptr_t *)(p))
#define MB_SFX_COUNT 17
#define MB_SFX_PAUSE 8
#define MB_SFX_KICK 6
#define MB_VOICE_STUCK 0
#define MB_VOICE_HURRYUP 1
#define MB_VOICE_DRAWGAME 2
#define MB_VOICE_DEATH 3
#define MB_VOICE_THROW 4
#define MB_VOICE_COUNT 5
#define PROGMEM
struct TrackStruct{u8 priority,fxPatchNo,patchPlayingTime,patchNextDeltaTime,note,patchNo,noteVol;bool patchPlaying; const char *patchCommandStreamPos;};
struct TrackStruct tracks[5];
struct PatchStruct{u8 type; const char *cmdStream;u8 wave;};
const char commands[]={0,0};
struct PatchStruct patches[42]; const struct PatchStruct *patchPointers=patches;
struct{struct{struct{struct{u16 barrel;u8 params;}noise;}type;}channels;}mixer;
int calls; u8 last_note_channel;
bool playSong=true;static u8 music5_patch,music5_note,music5_volume;
void TriggerNote(unsigned char,unsigned char,unsigned char,unsigned char);
void SetTriggerCommonValues(struct TrackStruct *t,u8 volume,u8 note){t->noteVol=volume;t->patchPlaying=true;t->note=note;t->patchPlayingTime=0;calls++;}
void SetMixerNote(u8 channel,u8 note){(void)note;last_note_channel=channel;}
u8 last_wave=255;int wave_calls;
void SetMixerWave(u8 channel,u8 wave){(void)channel;last_wave=wave;wave_calls++;}
void reset(){memset(tracks,0,sizeof(tracks));music5_volume=0;calls=0;wave_calls=0;for(int p=0;p<42;p++){patches[p].cmdStream=commands;patches[p].type=2;patches[p].wave=7;}patches[39].type=patches[27].type=0;patches[3].type=patches[23].type=patches[24].type=1;}
'''
checks=r'''
int main(){
 reset(); tracks[0].priority=9;tracks[0].note=65;tracks[1].patchNo=1;
 TriggerFx(13,255,true);assert(tracks[4].fxPatchNo==13 && tracks[4].priority==1);
 assert(last_wave==patches[13].wave);
 int wave_count=wave_calls;PatchCommand02(4,19);assert(wave_calls==wave_count);
 PatchCommand02(0,19);assert(last_wave==19 && wave_calls==wave_count+1);
 assert(tracks[0].priority==9 && tracks[0].note==65 && tracks[1].patchNo==1);
 TriggerFx(13,255,false);assert(calls==1); /* duplicate does not steal another voice */
 TriggerFx(13,255,true);assert(calls==2 && last_note_channel==4);
 TriggerFx(21,255,true);assert(tracks[4].fxPatchNo==21 && last_note_channel==4);
 TriggerFx(5,255,true);assert(tracks[4].fxPatchNo==5);
 assert(tracks[1].priority==0 && tracks[2].priority==0);
 MbMidiVoice(MB_VOICE_STUCK,false);assert(tracks[4].fxPatchNo==40);
 int previous=calls;MbMidiVoice(MB_VOICE_STUCK,false);assert(calls==previous);
 reset();TriggerFx(11,255,false);assert(tracks[4].fxPatchNo==11);
 TriggerFx(10,255,true);assert(calls==1 && tracks[4].fxPatchNo==11);
 TriggerFx(11,255,false);assert(calls==1);
 TriggerFx(3,255,true);assert(calls==2 && tracks[3].fxPatchNo==3);
 tracks[4].patchPlayingTime=8;TriggerFx(10,255,true);
 assert(calls==3 && tracks[4].fxPatchNo==10);
 reset();TriggerFx(11,255,false);MbMidiSfx(MB_SFX_PAUSE,true);
 assert(calls==3 && tracks[4].fxPatchNo==16 && tracks[1].fxPatchNo==39);
 reset();TriggerFx(3,255,false);assert(tracks[3].fxPatchNo==3 && calls==1);
 TriggerFx(23,255,false);assert(calls==1); /* protect explosion attack */
 tracks[3].patchPlayingTime=4;TriggerFx(23,255,false);assert(calls==2 && tracks[3].fxPatchNo==23);
 TriggerFx(23,255,false);assert(calls==2);
 assert(mixer.channels.type.noise.barrel==0x101 && mixer.channels.type.noise.params==1);
 reset();patches[9].type=1;MbMidiSfx(MB_SFX_KICK,true);
 assert(calls==2 && tracks[3].fxPatchNo==9 && tracks[4].fxPatchNo==10);
 reset(); tracks[0].priority=9; tracks[0].note=65;
 MbMidiSfx(MB_SFX_PAUSE,true);
 assert(calls==2 && tracks[4].fxPatchNo==16 && tracks[1].fxPatchNo==39);
 assert(last_wave==patches[39].wave); /* no transient from the bass wave */
 assert(tracks[0].priority==9 && tracks[0].note==65);
 MbMidiSfx(MB_SFX_PAUSE,true);
 assert(calls==4 && tracks[4].fxPatchNo==16 && tracks[1].fxPatchNo==39);
 reset();TriggerNote(4,27,70,90);assert(tracks[4].priority==0 && tracks[4].note==70 && last_wave==7);
 TriggerFx(13,255,true);assert(tracks[4].priority==1);
 TriggerNote(4,27,72,90);assert(tracks[4].note==80 && tracks[4].priority==1);
 tracks[4].patchPlaying=false;tracks[4].priority=0;ResumeChannel5Music();
 assert(tracks[4].note==72 && tracks[4].noteVol==90 && tracks[4].priority==0);
 reset();patches[27].wave=1;TriggerNote(0,27,70,90);
 assert(last_wave==1 && tracks[0].noteVol==90); /* compact patches need no PC_WAVE */
 TriggerNote(0,27,70,0);assert(tracks[0].noteVol==0);
 TriggerFx(13,255,true);TriggerNote(4,27,72,0);
 tracks[4].patchPlaying=false;tracks[4].priority=0;int n=calls;ResumeChannel5Music();assert(calls==n);
 reset();MbMidiVoice(MB_VOICE_HURRYUP,false);assert(tracks[4].fxPatchNo==7);
 MbMidiVoice(MB_VOICE_DRAWGAME,false);assert(tracks[4].fxPatchNo==41);
 MbMidiVoice(MB_VOICE_DEATH,false);assert(tracks[4].fxPatchNo==11);
 tracks[4].patchPlayingTime=8;MbMidiVoice(MB_VOICE_THROW,true);assert(tracks[4].fxPatchNo==26);
 n=calls;MbMidiVoice(MB_VOICE_COUNT,true);assert(calls==n);
 puts("PASS: stock tuning and bank bounds; channel 5 fixed-wave metadata, SFX preemption/music restoration, noise routing, and protected death attack");
}
'''
with tempfile.TemporaryDirectory(prefix='mb-midi-test-') as tmp:
    p=Path(tmp); cpp=p/'test.cpp'; exe=p/'test'
    sfx=(R/'midi_sfx.h').read_text()
    sfx=sfx[sfx.index('static void MbMidiSfx'):sfx.rindex('#endif')]
    cpp.write_text(harness+'\n'+resume+'\n'+wave_command+'\n'+allocator+'\n'+trigger_note+'\n'+sfx+'\n'+checks)
    subprocess.run(['g++','-std=c++11','-O2',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
