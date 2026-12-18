"""Execute the actual HUD AVR instructions: pixels, SPI deadlines and cycles."""
from pathlib import Path
import re,random,runpy,subprocess,tempfile,shutil
R=Path(__file__).resolve().parents[1]
s=(R/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
s=s.split('rcproam_vm_rom_hud_target:',1)[1].split('.section .progmem.data',1)[0]
code=[];labels={}
for line in re.sub(r'/\*.*?\*/','',s,flags=re.S).splitlines():
 line=line.strip()
 if not line:continue
 if line.endswith(':'):labels[line[:-1]]=len(code)
 else:code.append(line)
font=bytes(int(v) for row in (R/'assets/hud_font.inc').read_text().splitlines() if row.startswith('.byte ') for v in row[6:].split(','))
assert len(font)==136
def raster(tiles,row,base):
 regs=[0]*32;regs[20]=tiles[1];regs[21]=255;cycles=pc=0;carry=zero=False
 pixels=[];times=[];spi_index=2;ready=0;next_id=0
 def reg(v):return int(v[1:]) if re.fullmatch(r'r\d+',v) else {'XL':26,'XH':27,'ZL':30,'ZH':31}.get(v,0)
 def imm(v):
  if v.startswith(('lo8(','hi8(')):
   value=eval(v[4:-1].replace('rcproam_vm_hud_font',str(base)),{'__builtins__':{}},{})
   return (value>>(8 if v.startswith('hi8') else 0))&255
  return int(v)
 while pc<len(code):
  parts=code[pc].split(None,1);op=parts[0];args=parts[1].split(',') if len(parts)>1 else [];pc+=1
  if op=='rjmp':assert args[0]=='.Lscanline_done';cycles+=2;break
  if op=='brne':
   cycles+=1
   if not zero:cycles+=1;pc=labels[args[0]]
   continue
  if op=='nop':cycles+=1;continue
  a=reg(args[0]);b=reg(args[1]) if len(args)>1 else 0
  cost=1
  if op=='lds':regs[a]=192-row;cost=2
  elif op=='ldi':regs[a]=imm(args[1])
  elif op=='neg':regs[a]=(-regs[a])&255;carry=regs[a]!=0;zero=regs[a]==0
  elif op=='andi':regs[a]&=imm(args[1]);zero=regs[a]==0
  elif op=='mov':regs[a]=regs[b]
  elif op=='movw':regs[a:a+2]=regs[b:b+2]
  elif op=='clr':regs[a]=0;zero=True
  elif op=='mul':value=regs[a]*regs[b];regs[0]=value&255;regs[1]=value>>8;cost=2
  elif op in ('add','adc','subi','sbci','sbc'):
   subtract=op in ('subi','sbci','sbc');v=imm(args[1]) if op in ('subi','sbci') else regs[b]
   value=regs[a]+(-v if subtract else v)+((-int(carry) if subtract else int(carry)) if op in ('adc','sbci','sbc') else 0)
   carry=value<0 if subtract else value>255;regs[a]=value&255;zero=regs[a]==0
  elif op=='lsl':carry=bool(regs[a]&128);regs[a]=regs[a]*2&255;zero=regs[a]==0
  elif op=='dec':regs[a]=(regs[a]-1)&255;zero=regs[a]==0
  elif op=='lpm':
   address=regs[30]+256*regs[31]-base
   assert 0<=address<len(font),address
   regs[a]=font[address];cost=3
  elif op=='in':
   assert cycles>=ready,(cycles,ready)
   regs[a]=next_id
  elif op=='out':
   if args[0]=='PIXOUT':pixels.append(regs[b]);times.append(cycles)
   else:
    assert cycles>=ready
    next_id=tiles[spi_index] if spi_index<len(tiles) else 15
    spi_index+=1;ready=cycles+16
  else:raise AssertionError(op)
  cycles+=cost
 assert pixels==[255 if font[t*8+row]&(128>>x) else 0 for t in tiles for x in range(8)],(tiles,row,pixels)
 assert times==[24+6*i for i in range(224)],times
 assert cycles==1370 and regs[1]==0 and regs[23]==0,cycles
random.seed(4)
for base in (0x1fc8,0x2080):
 for row in range(8):
  for glyph in range(17):raster([16]+[glyph]*27,row,base)
  for _ in range(10):raster([16]+[random.randrange(17) for _ in range(27)],row,base)
gui=(R/'assets/gui_bank.h').read_text()
ofs=list(map(int,re.search(r'rcp_banner_gui_ofs[^=]*=\{([^}]+)',gui)[1].split(',')))
assert ofs[-1]==ofs[-2], 'normal HUD must claim zero compositor cells'
source=(R/'RcProAm.c').read_text()
def function(signature):
 start=source.index(signature);return source[start:source.index('\n}',start)+2]
test='''#include <stdint.h>
#include <assert.h>
#include <string.h>
#define RCP_BANNER_SPI 0u
#define RCP_UI_RACE 5u
uint8_t hud_speed,gui_art[13],local_player,race_order[4],screen[28];
struct {uint8_t lap;} feedback;
struct {uint8_t screen;} ui;
unsigned writes,pumps,flag,remaining;
void RcpSpiWrite(unsigned at,unsigned n,const uint8_t *p){assert(at+n<=28);memcpy(screen+at,p,n);writes++;}
unsigned GetVsyncFlag(void){return flag;}
void ClearVsyncFlag(void){flag=0;}
unsigned prep_lines_left(void){return remaining;}
void RcpFrontendPump(void){pumps++;flag=1;}
void RcpReadControllers(void){}
'''+function('static uint8_t hud_digit(uint8_t field){')+'\n'+function('static void hud_update(void){')+'\n'+function('static void WaitFreshVsync(void){')+'''
int main(void){
 for(unsigned lap=1;lap<=3;lap++)for(unsigned speed=0;speed<128;speed++)for(unsigned pos=0;pos<4;pos++){
  local_player=0;for(unsigned i=0;i<4;i++)race_order[i]=(i+4-pos)%4;
  hud_speed=speed;feedback.lap=lap;memset(gui_art,255,sizeof gui_art);writes=0;
  hud_update();assert(writes==3);hud_update();assert(writes==3);
  assert(screen[3]==pos+1 && screen[10]==lap);
  assert(screen[18]==speed/100 && screen[19]==speed/10%10 && screen[20]==speed%10);
 }
 for(unsigned race=0;race<2;race++)for(unsigned pending=0;pending<2;pending++)for(unsigned left=0;left<=80;left++){
  ui.screen=race?RCP_UI_RACE:0;flag=pending;remaining=left;pumps=0;WaitFreshVsync();
  assert(!flag);assert(pumps==!(race && pending && left>=55));
 }
 return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'hud.c').write_text(test)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2',str(p/'hud.c'),'-o',str(p/'hud')],check=True)
 subprocess.run([str(p/'hud')],check=True)
runpy.run_path(str(R/'tools/validate_hud_scroll.py'))
print('PASS actual C HUD writes/cache and guarded reuse of fresh preparation windows')
print('PASS ROM HUD: all glyphs/rows, mixed tile IDs, page carries, SPI deadlines, 224 six-clock pixels; zero compositor cells')
