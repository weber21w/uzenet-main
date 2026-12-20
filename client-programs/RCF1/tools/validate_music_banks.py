"""Exercise actual foreground audio C across both playlist loops and cues."""
import re, shutil, subprocess, tempfile
from pathlib import Path
root = Path(__file__).resolve().parents[1]
source = (root/'audio/m18_adpcm_audio.c').read_text()
source = re.sub(r'^#include.*\n', '', source, flags=re.M)
shim = r'''
#include <stdint.h>
#include <assert.h>
#include "title_adpcm4.h"
#include "m18_adpcm_audio.h"
#define PROGMEM
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define cli() ((void)0)
#define _BV(n) (1u<<(n))
#define PA4 4
static uint8_t SREG,PORTA,GPIOR0,GPIOR1,GPIOR2;
static void RcpWaitHsyncWindow(uint16_t cycles){(void)cycles;}
'''
test = r'''
static uint32_t get24(volatile uint8_t *p){return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16);}
static uint16_t get16(volatile uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
int main(void){
 for(uint8_t race=0;race<2;race++){
  M18AudioPlayMusic(race);
  uint8_t first=race?M18_ADPCM_MENU_SEG_COUNT:0;
  uint8_t end=race?M18_ADPCM_SEG_COUNT:M18_ADPCM_MENU_SEG_COUNT;
  assert(spiram_adpcm_music_active && spiram_adpcm_spi_enabled);
  assert(get24(spiram_adpcm_music_refill_pos)==M18_AUDIO_SPI_BASE+music_segments[first].off);
  assert(get16(spiram_adpcm_music_refill_pairs)==music_segments[first].pairs);
  for(unsigned boundary=1;boundary<100;boundary++){
   uint8_t i=first+boundary%(end-first);
   assert(get24(spiram_adpcm_music_stream_start)==M18_AUDIO_SPI_BASE+music_segments[i].off);
   assert(get16(spiram_adpcm_music_total_pairs)==music_segments[i].pairs);
   spiram_adpcm_music_boundary_pending=1;MbAdpcmVsyncService();
   assert(!spiram_adpcm_music_boundary_pending);
  }
  M18AudioPlayCue(M18_AUDIO_SFX_FINISH);
  assert(!spiram_adpcm_music_active && spiram_adpcm_sfx_pending);
 }
 M18AudioPlayMusic(0);
 assert(music_first==0 && music_end==M18_ADPCM_MENU_SEG_COUNT);
 assert(!spiram_adpcm_sfx_pending && spiram_adpcm_music_active);
 return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'audio_test.c';path.write_text(shim+source+test)
    exe=Path(tmp)/'audio_test'
    subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',
                    '-I'+str(root/'audio'),str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS actual audio C: separate menu/race start addresses, 99 boundaries each, loop isolation, finish cue, menu return')
