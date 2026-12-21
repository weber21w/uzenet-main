"""Check SFA2's actual ADPCM lookup planes and Barbarian's compressed producer."""
from pathlib import Path
import re,subprocess,tempfile,json,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from build_sfx_vsync import assets
from adpcm_codec import decode_precedent
ROOT=Path(__file__).resolve().parents[1]
text=(ROOT/'platform/sfa2/mixer/generated/three_luts.inc').read_text()
def plane(name):
    textpart=text.split(name+':',1)[1].split('.section',1)[0]
    return [int(v) for line in textpart.splitlines() if '.byte' in line for v in line.split('.byte')[1].split(',') if v.strip()]
delta=plane('audio_aux_delta');nextstate=plane('audio_aux_next')
directory=[int(v) for pair in re.findall(r'(?m)^\s*(\d+),(\d+),',(ROOT/'data/sfx-dir.inc').read_text()) for v in pair]
data=(ROOT/'data/BARB-SND.DAT').read_bytes()
total=0
for sample in range(24):
    end,length=directory[sample*2:sample*2+2]
    state=0;acc=128;decoded=bytearray()
    for packed in data[end-length:end]:
        for shift in (0,2,4,6):
            index=state*2|((packed>>shift)&3)
            acc=(acc+delta[index])&255;state=nextstate[index];decoded.append(acc)
    oracle=decode_precedent(data[end-length:end],2,length*4)
    assert decoded==oracle,('SFA2 ADPCM table mismatch',sample)
    total+=len(decoded)

source=re.sub(r'^#include.*\n','',(ROOT/'platform/audio.c').read_text(),flags=re.M)
defines='\n'.join(re.findall(r'^#define BARB_SFX_.*$',(ROOT/'Barbarian.h').read_text(),re.M))
prefix=r'''
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef uint32_t u32;
#include "platform/audio.h"
#define PROGMEM
#define BARB_SFA_VIDEO 1
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
@DEFINES@
#include "data/sfx-huff-dir.inc"
static u8 data[49392+16],expected[52420];
static const u16 rawStarts[]={@STARTS@};
volatile u8 walk_busy;
u8 barbPauseState[4];
void AudioRefill(void);
void AudioBusWait(u16 n){assert(n<=32);}
void SpiRamReadInto(u8 bank,u16 address,u8 *p,u16 n){assert(bank==1&&address+n<=sizeof data);memcpy(p,data+address,n);}
'''.replace('@DEFINES@',defines)
bank,rows,raws=assets();prefix=prefix.replace('@STARTS@',','.join(str(sum(map(len,raws[:i]))) for i in range(24)))
driver=r'''
int main(int argc,char **argv){
 assert(argc==3);FILE *f=fopen(argv[1],"rb");assert(f&&fread(data,1,49392,f)==49392);fclose(f);
 f=fopen(argv[2],"rb");assert(f&&fread(expected,1,sizeof expected,f)==sizeof expected);fclose(f);
 for(u8 s=0;s<24;s++){
  AudioHalt(-1);AudioPlay(1,s,0);assert(spiram_adpcm_sfx_active[0]==2);
  assert(spiram_adpcm_sfx_pending_volume[0]==BARB_AUDIO_SFX_GAIN);
  spiram_adpcm_sfx_active[0]=1;
  u16 length=sfx_dir[s*2+1],start=rawStarts[s];
  for(u16 i=0;i<length;i++){
   if(!(i%7))AudioRefill();u8 tail=audio_sfx_tail[0];
   assert(audio_sfx_head[0]!=tail&&audio_sfx_ring[0][tail]==expected[start+i]);
   audio_sfx_tail[0]=(tail+1)%96;
  }
  assert(audio_sfx_eof[0]&&!barbAudioRemaining[0]&&audio_sfx_head[0]==audio_sfx_tail[0]);
 }
 AudioHalt(-1);AudioPlay(1,BARB_SFX_PREPARE,0);AudioPlay(2,BARB_SFX_HIT1,0);
 assert(spiram_adpcm_sfx_active[0]==2&&spiram_adpcm_sfx_active[1]==2);
 u16 before0=barbAudioStarts[0],before1=barbAudioStarts[1];AudioPlay(-1,BARB_SFX_MISS,0);
 assert(barbAudioStarts[0]==before0&&barbAudioStarts[1]==before1);
 AudioPlay(1,BARB_SFX_BLOCK1,0);
 assert(barbAudioStarts[0]==sfx_dir[BARB_SFX_BLOCK1*2]&&barbAudioStarts[1]==before1);
 AudioHalt(1);assert(!spiram_adpcm_sfx_active[0]&&spiram_adpcm_sfx_active[1]);
 AudioHalt(-1);assert(!spiram_adpcm_sfx_active[1]);
 AudioDeathBell(BARB_SFX_DEATHFALL);assert(barbDeathBellFields==86&&barbDeathBellRings==8);
 AudioHalt(1);assert(barbDeathBellFields==86&&barbDeathBellRings==8);
 AudioHalt(4);assert(!barbDeathBellFields&&!barbDeathBellRings);
 AudioDeathBell(BARB_SFX_DECAPITATED);assert(barbDeathBellFields==95&&barbDeathBellRings==8);
 for(u8 owner=0;owner<2;owner++)for(u8 mode=1;mode<=4;mode++){
  barbPauseState[0]=(owner?128:0)|mode;AudioAdvance(6);
  assert(barbDeathBellFields==95&&barbDeathBellRings==8);
 }
 barbPauseState[0]=0;AudioAdvance(6);assert(barbDeathBellFields==89&&barbDeathBellRings==8);
 AudioHalt(-1);assert(!barbDeathBellFields&&!barbDeathBellRings);
}
'''
with tempfile.TemporaryDirectory(prefix='barb-sfa-audio-') as folder:
    c=Path(folder)/'test.c';exe=Path(folder)/'test';c.write_text(prefix+source+driver)
    subprocess.run(['gcc','-O1','-std=gnu99','-fsanitize=address,undefined','-I'+str(ROOT),str(c),'-o',str(exe)],check=True)
    expected=Path(folder)/'expected.bin';expected.write_bytes(b''.join(raws))
    subprocess.run([str(exe),str(ROOT/'data/BARB-SFX.DAT'),str(expected)],check=True)
(ROOT/'build/audio-check/sfa-results.json').write_text(json.dumps(dict(passed=True,effects=24,decoded_samples=total,
    mixer='platform/sfa2/mixer/three.s',format='ADPCM2',music_assets_ported=False),indent=2)+'\n')
print(f'SFA2 audio: {total} samples from all 24 effects match the converter oracle; compressed FIFO and two lanes pass')
