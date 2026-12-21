"""Exercise the actual streamed catalog producer across complete loops/cue changes."""
from pathlib import Path
import json,subprocess,tempfile,struct,wave,re,sys
R=Path(__file__).resolve().parents[1]
if (R/'data/resident-score-layout.json').exists():
    subprocess.run([sys.executable,str(R/'tests/check_resident_music.py')],check=True)
    raise SystemExit(0)
meta=json.loads((R/'data/sid-catalog.json').read_text())
out=R/'build/sid';out.mkdir(exist_ok=True);previews=out/'previews';previews.mkdir(exist_ok=True)
prefix=r'''
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
#define SID_HOST 1
#define PROGMEM
#define pgm_read_dword(p) (*(const u32 *)(p))
#include "platform/audio.h"
#include "data/sid-music.h"
static u8 spi[BARB_SID_RING_BYTES];
volatile u8 audio_music_ring[192],audio_music_head,audio_music_tail,audio_music_underruns;
volatile u8 spiram_adpcm_music_accumulator,spiram_adpcm_music_volume,spiram_adpcm_music_active,audio_music_eof;
static u8 GPIOR0,walk_busy,current;
static FILE *source,*trace;
static unsigned diskCalls,diskMax;
static u32 sampleClock;
static void SidRefill(void);
void AudioBusWait(u16 n){assert(n&&n<=96);}
void SpiRamReadInto(u8 b,u16 a,u8 *p,u16 n){
 u32 address=((u32)b<<16)|a;assert(address>=BARB_SID_SPI_A&&address+n<=BARB_SID_SPI_A+BARB_SID_RING_BYTES);
 memcpy(p,spi+address-BARB_SID_SPI_A,n);
}
void SpiRamWriteFrom(u8 b,u16 a,u8 *p,u16 n){
 u32 address=((u32)b<<16)|a;assert(address>=BARB_SID_SPI_A&&address+n<=BARB_SID_SPI_A+BARB_SID_RING_BYTES);
 memcpy(spi+address-BARB_SID_SPI_A,p,n);
}
u8 SidDiskRead(u32 a,u8 *p,u8 n){
 assert(a>=BARB_SID_FILE_OFFSET&&a+n<=BARB_SID_FILE_OFFSET+BARB_SID_BYTES);
 if(n>diskMax)diskMax=n;
 if(sampleClock%151800>=5000&&sampleClock%151800<6518)return 0; /* 100 ms SD outage every 10 s */
 diskCalls++;if(!(diskCalls%29))return 0; /* temporary SD busy */
 assert(!fseek(source,a-BARB_SID_FILE_OFFSET,SEEK_SET));assert(fread(p,1,n,source)==n);
 if(!(diskCalls%13))SidRefill(); /* FAT traversal callback must not recurse into SD */
 return 1;
}
static void RecordPacket(u16 n,const u8 *p){fputc(current,trace);fputc(n&255,trace);fputc(n>>8,trace);fwrite(p,1,15,trace);}
'''
driver=r'''
int main(int argc,char **argv){
 assert(argc==4);source=fopen(argv[1],"rb");trace=fopen(argv[2],"wb");assert(source&&trace);
 const u32 counts[3]=@COUNTS@;
 for(current=1;current<=3;current++){
  sampleClock=0;SidSelect(current);for(u8 j=0;j<32&&!spiram_adpcm_music_active;j++)SidRefill();
  assert(spiram_adpcm_music_active&&spiram_adpcm_music_volume==BARB_AUDIO_MUSIC_GAIN);
  char name[1024];snprintf(name,sizeof name,"%s/song-%02u.raw",argv[3],current);FILE *audio=fopen(name,"wb");assert(audio);
  u16 before=sidLoops;u8 packed=0;
  for(u32 i=0;i<counts[current-1]*2+15180;i++){
   sampleClock=i;if(!(i&15))SidRefill();
   if(!(i&1)){
    assert(audio_music_head!=audio_music_tail);packed=audio_music_ring[audio_music_tail];
    u8 t=audio_music_tail+1;if(t==192)t=0;audio_music_tail=t;
   }
   if(i<15180*20)fputc(((i&1)?packed>>4:packed&15)<<4,audio);
  }
  fclose(audio);assert((u16)(sidLoops-before)>=2&&!audio_music_underruns&&!sidFault);
 }
 fclose(source);fclose(trace);assert(diskMax==sizeof sidDisk);
 printf("DISK %u %u\n",diskCalls,diskMax);return 0;
}
'''.replace('@COUNTS@','{'+','.join(str(t['samples'])+'UL' for t in meta['tracks'])+'}')
code=(R/'platform/sid.inc').read_text().replace('sidPackets++;return !sidFault;','RecordPacket(sidRemaining,sidParameters);sidPackets++;return !sidFault;')
with tempfile.TemporaryDirectory(prefix='sid-stream-') as t:
    c=Path(t)/'check.c';exe=Path(t)/'check';records=Path(t)/'trace'
    c.write_text(prefix+code+driver)
    subprocess.run(['gcc','-std=gnu99','-O2','-fsanitize=address,undefined','-I'+str(R),str(c),'-o',str(exe)],check=True)
    run=subprocess.run([str(exe),str(R/'data/BARB-SID.DAT'),str(records),str(previews)],check=True,capture_output=True,text=True)
    label,disk_calls,disk_max=run.stdout.split();assert label=='DISK'
    actual=records.read_bytes()
archive=(R/'data/BARB-SID.DAT').read_bytes();state=[bytearray(15) for _ in range(3)]
positions=[t['begin'] for t in meta['tracks']];loops=[0,0,0];cases=0
for at in range(0,len(actual),18):
    song,n=struct.unpack_from('<BH',actual,at);i=song-1;p=positions[i]
    duration,mask=struct.unpack_from('<HH',archive,p);p+=4
    if duration==0:
        p=meta['tracks'][i]['loop'];loops[i]+=1
        duration,mask=struct.unpack_from('<HH',archive,p);p+=4
    for j in range(15):
        if mask>>j&1:state[i][j]=archive[p];p+=1
    assert duration==n and actual[at+3:at+18]==state[i],(cases,song,p)
    positions[i]=p;cases+=1
gain=int(re.search(r'#define BARB_AUDIO_MUSIC_GAIN (\d+)',(R/'platform/audio.h').read_text())[1])
for song in (1,2,3):
    raw=(previews/f'song-{song:02d}.raw').read_bytes()
    pcm=bytes(128+(v*gain>>8)-(gain>>1) for v in raw)
    with wave.open(str(previews/f'song-{song:02d}.wav'),'wb') as w:
        w.setparams((1,1,15180,0,'NONE','not compressed'));w.writeframes(pcm)
report=dict(passed=True,tracks=3,packet_comparisons=cases,complete_loops=loops,
    spi_ring_bytes=meta["spi_ring_bytes"],simulated_sd_outage_ms=100,spi_ring_wrap=True,temporary_sd_busy=True,fat_callback_reentry=True,
    disk_calls=int(disk_calls),maximum_disk_burst=int(disk_max))
(out/'stream-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
