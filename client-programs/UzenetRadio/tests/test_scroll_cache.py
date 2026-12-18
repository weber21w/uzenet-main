"""Exercise actual text painters: static/held labels perform no SPI or staging."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'UzenetRadio.c').read_text()
a=s.index('static uint8_t scroll_paint(');b=s.index('static void draw_spi_text(',a)
c=s.index('static const char *audio_rate_P(');d=s.index('static const char *list_name_P(',c)
code=r'''
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include "radio_jitter_layout.h"
#define PSTR(s) (s)
#define strlen_P strlen
#define RADIO_SCROLL_GAP 4u
#define RADIO_SCROLL_HOLD 3u
typedef struct {uint8_t offset,hold,divider;} scroll_state_t;
static uint8_t memory[131072],screen[512],status_has_bit_depth;
static unsigned reads,stages;
static void ui_stage(uint8_t y){(void)y;++stages;}
static void ui_commit(void){}
static void paint(uint8_t x,uint8_t y,const void *text){const uint8_t*p=text;while(*p && x<32)screen[y*32+x++]=*p++;}
#define PrintRam(x,y,s) paint(x,y,s)
static void SpiRamReadInto(uint8_t bank,uint16_t at,uint8_t *out,uint16_t n){uint32_t address=((uint32_t)bank<<16)|at;assert(address+n<=sizeof memory);++reads;memcpy(out,memory+address,n);}
#define pgm_read_byte(p) (*(const uint8_t *)(p))
'''+s[a:b]+s[c:d]+r'''
int main(void){
 uint32_t address=UR_RADIO_METADATA_BASE;
 memcpy(memory+address,"ABCDEFGHIJKLMNO",15);
 scroll_state_t state={0,3,255};
 draw_scrolling_spi_line(2,3,10,address,4,PSTR("EMPTY"),&state);
 assert(!memcmp(screen+3*32+2,"ABCD      ",10));unsigned old_reads=reads,old_stages=stages;
 for(unsigned i=0;i<100;++i)draw_scrolling_spi_line(2,3,10,address,4,PSTR("EMPTY"),&state);
 assert(reads==old_reads && stages==old_stages);
 state=(scroll_state_t){0,3,255};
 draw_scrolling_spi_line(2,3,10,address,15,PSTR("EMPTY"),&state);
 old_reads=reads;old_stages=stages;
 for(unsigned i=0;i<4;++i)draw_scrolling_spi_line(2,3,10,address,15,PSTR("EMPTY"),&state);
 assert(reads==old_reads && stages==old_stages);
 draw_scrolling_spi_line(2,3,10,address,15,PSTR("EMPTY"),&state);
 assert(!memcmp(screen+3*32+2,"BCDEFGHIJK",10));
 /* Text replacement/page invalidation paints once, including trailing spaces. */
 state=(scroll_state_t){0,3,255};
 draw_scrolling_spi_line(2,3,10,address,0,PSTR("EMPTY"),&state);
 assert(!memcmp(screen+3*32+2,"EMPTY     ",10));
 state=(scroll_state_t){0,3,255};
 draw_scrolling_line(2,4,10,"SHORT",PSTR(""),&state);old_stages=stages;
 for(unsigned i=0;i<100;++i)draw_scrolling_line(2,4,10,"SHORT",PSTR(""),&state);
 assert(stages==old_stages && !memcmp(screen+4*32+2,"SHORT     ",10));
 puts("PASS: actual static/held text avoids all SPI/staging; scrolling advances, invalidation and trailing clears remain correct");
}
'''
with tempfile.TemporaryDirectory(prefix='radio-scroll-cache-') as folder:
 p=Path(folder);(p/'test.c').write_text(code)
 subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(r),str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
