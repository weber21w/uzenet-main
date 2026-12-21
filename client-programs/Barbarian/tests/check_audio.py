"""Verify production decoder, directory bounds, FIFO and replay suppression (WSL)."""
from pathlib import Path
import re,subprocess,tempfile,wave,json
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build/audio-check';out.mkdir(parents=True,exist_ok=True)
defines='\n'.join(re.findall(r'^#define BARB_SFX_.*$',(ROOT/'Barbarian.h').read_text(),re.M))
audio=(ROOT/'barbarian_audio.inc').read_text().replace('#include <util/atomic.h>','')
prefix=r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
#define PROGMEM
#define pgm_read_dword(p) (*(const u32 *)(p))
#define BARB_NET 1
#define BARB_SPIROFF_SFX_DATA 65536UL
#define BARB_M748_RENDER_START 104
#define BARB_M748_RENDER_LINES 112
#define M74_CFG_ENABLE 1
#define BARB_FB_ROW_BYTES 96
#define SDOFF_SFX_DATA 0
#define ATOMIC_BLOCK(x) for(u8 once=1;once;once=0)
#define ATOMIC_RESTORESTATE 0
@DEFINES@
#include "barbarian_audio.h"
#include "data/sfx-dir.inc"
static u8 m74_config,barbNetReplaying,barbLineBuf[96],data[50609];
static u32 barbUzeFirstSector;
volatile u8 sync_phase,sync_pulse;
static void BarbarianSpiReadBytes(u32 a,u8 *p,u8 n){
 assert(a>=65536&&a+n<=65536+sizeof data);for(u8 i=0;i<n;i++)p[i]=data[a-65536+i];
}
static void BarbarianSpiWriteBytes(u32 a,const u8 *p,u8 n){(void)a;(void)p;(void)n;}
static u8 BarbarianVideoDisableForBulkSpi(void){return 0;}
static void BarbarianVideoRestoreAfterBulkSpi(u8 n){(void)n;}
static void BarbarianSdStart(u32 a){(void)a;}
static u8 BarbarianSdReadU8(void){return 0;}
'''.replace('@DEFINES@',defines)
driver=r'''
int main(int argc,char **argv){
 assert(argc==3);FILE *f=fopen(argv[1],"rb");assert(f&&fread(data,1,sizeof data,f)==sizeof data);fclose(f);
 barbAudioLoaded=1;
 for(u8 s=0;s<BARB_SFX_COUNT;s++){
  BarbarianMixHaltChannel(-1);BarbarianMixPlayChannel(1,s,0);
  BarbAudioVoice *v=&barbAudioVoice[0];assert(v->active);
  char path[1024];snprintf(path,sizeof path,"%s/%u.raw",argv[2],s);f=fopen(path,"wb");assert(f);
  u32 samples=(u32)(v->end-v->start)*4;
  for(u32 n=0;n<samples;n++)fputc(BarbarianAudioSample(v),f);
  assert(BarbarianAudioSample(v)==128&&!v->active);fclose(f);
 }
 BarbarianMixPlayChannel(1,BARB_SFX_BLOCK1,-1);
 for(unsigned n=0;n<16000;n++)BarbarianAudioSample(&barbAudioVoice[0]);
 assert(barbAudioVoice[0].active);BarbarianMixHaltChannel(1);assert(!barbAudioVoice[0].active);
 barbNetReplaying=1;BarbarianMixPlayChannel(1,BARB_SFX_PREPARE,0);assert(!barbAudioVoice[0].active);
 barbNetReplaying=0;BarbarianMixPlayChannel(1,BARB_SFX_PREPARE,0);
 BarbarianMixPlayChannel(2,BARB_SFX_HIT1,0);assert(barbAudioVoice[0].active&&barbAudioVoice[1].active);
 barbNetReplaying=1;BarbarianMixHaltChannel(-1);assert(barbAudioVoice[0].active&&barbAudioVoice[1].active);
 barbNetReplaying=0;
 for(unsigned i=0;i<1000;i++){
  BarbarianAudioRefill();assert((u8)(barbPcmHead-barbPcmTail)<=224);
  if(barbPcmHead!=barbPcmTail)barbPcmTail++;
 }
 BarbarianMixHaltChannel(-1);assert(barbPcmHead==barbPcmTail);
}
'''
with tempfile.TemporaryDirectory(prefix='barb-audio-') as d:
    c=Path(d)/'audio.c';exe=Path(d)/'audio'
    c.write_text(prefix+audio+driver)
    subprocess.run(['gcc','-std=gnu99','-O1','-fsanitize=address,undefined','-I'+str(ROOT),str(c),'-o',str(exe)],check=True)
    subprocess.run([str(exe),str(ROOT/'data/BARB-SND.DAT'),str(out)],check=True)

# Independent converter debug output is the oracle, including encoder padding.
with tempfile.TemporaryDirectory(prefix='barb-audio-reference-') as d:
    d=Path(d)
    config=d/'sound.cfg'
    selection=ROOT/'data/sfx-filter-search.json'
    if selection.exists():
        import hashlib
        manifest=json.loads(selection.read_text())
        assert hashlib.sha256((ROOT/'data/BARB-SND.DAT').read_bytes()).hexdigest()==manifest['sha256']
        raws=[ROOT/row['selected_input_file'] for row in manifest['results']]
        for row,path in zip(manifest['results'],raws):
            assert hashlib.sha256(path.read_bytes()).hexdigest()==row['selected_input_sha256']
    else:raws=sorted((ROOT/'resources/sfx').glob('*.raw'))
    config.write_text('1,1,-1,0,0,0,'+str(d/'sounds.dat')+',\n#ADPCM-DEBUG=1\n'+
                      ''.join(str(path)+',0,0,6,NULL\n' for path in raws))
    result=subprocess.run([str(ROOT.parents[1]/'bin/dconvert'),str(config)],cwd=d,capture_output=True,text=True)
    result.check_returncode()
    debug=sorted(d.glob('dconvert-adpcm-debug-line*.raw'),key=lambda p:int(re.search(r'line(\d+)',p.name)[1]))
    assert len(debug)==len(raws),(len(debug),result.stdout)
    for i,path in enumerate(debug):
        expected=path.read_bytes();actual=(out/f'{i}.raw').read_bytes()
        assert actual==expected,(raws[i].name,len(actual),len(expected),next((j for j,(a,b) in enumerate(zip(actual,expected)) if a!=b),None))
prepare=(out/'21.raw').read_bytes()
with wave.open(str(out/'prepare-decoded.wav'),'wb') as f:
    f.setnchannels(1);f.setsampwidth(1);f.setframerate(15180);f.writeframes(prepare)
(out/'results.json').write_text(json.dumps(dict(passed=True,samples=sum((out/f'{i}.raw').stat().st_size for i in range(24)),
    effects=24,oracle='dconvert transform 6 debug output',hardware_tested=False),indent=2)+'\n')
print('Audio: all 24 effects match dconvert debug output; loop, halt, FIFO wrap, two lanes and replay checks passed')
