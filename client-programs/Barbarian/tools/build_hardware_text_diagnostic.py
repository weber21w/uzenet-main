"""Build a RAM-independent text display for SPI/SD handoff diagnosis."""
from pathlib import Path
import ast,hashlib,json,re,subprocess,sys
R=Path(__file__).resolve().parents[1];O=R/'build/hardware-white/text-diagnostic';O.mkdir(parents=True,exist_ok=True)
K=R/'platform/kernel';UP=R.parents[1]/'kernel';V=R/'platform/sfa2'
# Read the existing font definitions without running their asset packer.
tree=ast.parse((R/'tools/build_menu_font.py').read_text())
patterns=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='patterns' for t in n.targets))
pixels=[]
for char in range(32,91):
 pattern=patterns.get(chr(char),'0'*15)
 for y in range(8):
  for x in range(6):pixels.append(255 if 1<=x<4 and 1<=y<6 and pattern[(y-1)*3+x-1]=='1' else 0)
(O/'font.inc').write_text('const u8 diagnosticFont[] PROGMEM={'+','.join(map(str,pixels))+'};\n')
source=r'''
#include <uzebox.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "font.inc"
volatile u8 walk_ready,walk_busy,walk_missed;
u8 barbPauseState[4];
volatile u8 diagnosticStage,diagnosticReady,diagnosticMount;
u8 written[107],received[107];
typedef struct {u32 address;u8 ok,index,expected,actual;} Result;
Result diagnosticResults[10];
u8 diagnosticMode[2],diagnosticSingle[2],diagnosticCs[2];
static FATFS filesystem;
void AudioRefill(void){}
extern void BarbGraphicsWrite(u32,const u8 *,u8),BarbGraphicsRead(u32,u8 *,u8);
static u8 Transfer(u8 value){
 (void)SPSR;(void)SPDR;SPDR=value;
 while(!(SPSR&_BV(SPIF)));
 return SPDR;
}
static u8 Mode(void){
 PORTA&=~_BV(PA4);Transfer(5);u8 value=Transfer(255);PORTA|=_BV(PA4);return value;
}
static void Header(u8 command,u32 address){
 PORTA&=~_BV(PA4);Transfer(command);Transfer(address>>16);Transfer(address>>8);Transfer(address);
}
static void PollWrite(u32 address){
 Header(2,address);for(u8 i=0;i<107;i++)Transfer(written[i]);PORTA|=_BV(PA4);
}
static void PollRead(u32 address){
 Header(3,address);for(u8 i=0;i<107;i++)received[i]=Transfer(255);PORTA|=_BV(PA4);
}
static void PrintResult(u8 row,const char *label,u8 ok){
 Print(1,row,label);Print(24,row,ok?PSTR("PASS"):PSTR("FAIL"));
}
static void Tests(u8 phase,u8 row){
 diagnosticStage=2+phase;
 diagnosticCs[phase]=PORTD;
 diagnosticSingle[phase]=SpiRamInit();diagnosticMode[phase]=Mode();
 Print(1,row,PSTR("MODE:"));PrintHexByte(7,row,diagnosticMode[phase]);
 Print(11,row,PSTR("SD CS:"));PrintHexByte(18,row,diagnosticCs[phase]&64);
 Print(22,row,diagnosticSingle[phase]?PSTR("SINGLE PASS"):PSTR("SINGLE FAIL"));
 const u32 addresses[]={0,27392,41088,53599,65520,65536,116145,126720,128600,129024,130945};
 u8 first=255;
 for(u8 kind=0;kind<5;kind++){
  Result *result=&diagnosticResults[phase*5+kind];result->ok=1;
  for(u8 a=0;a<sizeof(addresses)/sizeof(addresses[0]);a++){
   u32 address=addresses[a];
   for(u8 i=0;i<107;i++)written[i]=(u8)(i*37+a*19+11+kind);
   memset(received,0,sizeof received);
   if(kind==1||kind==3)BarbGraphicsWrite(address,written,107);
   else if(kind==4)SpiRamWriteFrom(address>>16,address,written,107);
   else PollWrite(address);
   if(kind==2||kind==3)BarbGraphicsRead(address,received,107);
   else if(kind==4)SpiRamReadInto(address>>16,address,received,107);
   else PollRead(address);
   for(u8 i=0;i<107;i++)if(written[i]!=received[i]){
    result->ok=0;result->address=address;result->index=i;
    result->expected=written[i];result->actual=received[i];break;
   }
   if(!result->ok)break;
  }
  if(!result->ok&&first==255)first=phase*5+kind;
  switch(kind){
   case 0:PrintResult(row+1+kind,PSTR("POLL WRITE / POLL READ"),result->ok);break;
   case 1:PrintResult(row+1+kind,PSTR("ASM WRITE / POLL READ"),result->ok);break;
   case 2:PrintResult(row+1+kind,PSTR("POLL WRITE / ASM READ"),result->ok);break;
   case 3:PrintResult(row+1+kind,PSTR("ASM WRITE / ASM READ"),result->ok);break;
   default:PrintResult(row+1+kind,PSTR("STOCK WRITE / READ"),result->ok);break;
  }
 }
 if(first!=255){
  Result *result=&diagnosticResults[first];u8 y=row+6;
  Print(1,y,PSTR("ADDR:"));PrintHexLong(6,y,result->address);
  Print(15,y,PSTR("BYTE:"));PrintHexByte(20,y,result->index);
  Print(24,y,PSTR("W:"));PrintHexByte(26,y,result->expected);
  Print(30,y,PSTR("R:"));PrintHexByte(32,y,result->actual);
 }
}
int main(void){
 GPIOR0=GPIOR1=GPIOR2=0;SetFontTable(diagnosticFont);SetTileTable(diagnosticFont);ClearVram();
 Print(3,0,PSTR("BARBARIAN SPI DIAGNOSTIC 4"));
 Print(1,2,PSTR("BEFORE SD INITIALIZATION"));
 PORTD|=_BV(PD6);DDRD|=_BV(PD6);
 PORTA|=_BV(PA4);DDRA|=_BV(PA4);
 DDRB|=_BV(PB7)|_BV(PB5);SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
 Transfer(255);Transfer(255);
 Tests(0,3);
 diagnosticStage=4;
 diagnosticMount=pf_mount(&filesystem);
 Print(1,11,PSTR("SD MOUNT RESULT:"));PrintHexByte(19,11,diagnosticMount);
 Print(1,12,PSTR("AFTER SD INITIALIZATION"));Tests(1,13);
 if(!diagnosticMount){
  u8 result=pf_open("BARBARIN.UZE");PrintResult(22,PSTR("OPEN BARBARIN.UZE"),result==0);
  if(!result){
   WORD got=0;result=pf_read(received,16,&got);
   PrintResult(23,PSTR("READ GAME HEADER"),!result&&got==16&&!memcmp(received,"UZEBOX",6));
   for(u8 i=0;i<107;i++)written[i]=(u8)(i*37+11);
   BarbGraphicsWrite(0,written,107);BarbGraphicsRead(0,received,107);
   PrintResult(24,PSTR("ASM RAM AFTER SD READ"),!memcmp(written,received,107));
  }
 }else Print(1,23,PSTR("NO SD: FILE TEST SKIPPED"));
 Print(1,26,PSTR("REPORT FAIL ROWS AND HEX VALUES"));
 diagnosticStage=9;diagnosticReady=1;
 for(;;)WaitVsync(1);
}
'''
(O/'main.c').write_text(source)
(O/'kernel.s').write_text((K/'uzeboxVideoEngineCore.s').read_text())
(O/'pff.c').write_text((R/'default/sfa/pff.c').read_text())
flags=['-mmcu=atmega644','-Os','-g','-std=gnu99','-ffunction-sections','-fdata-sections',
 '-DF_CPU=28636360UL','-DVIDEO_MODE=1','-DINTRO_LOGO=0','-DSOUND_MIXER=3',
 '-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=240',
 '-DAUDIO_OUT_VSYNC_CYCLES=62','-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1',
 '-DBARB_SFA_VIDEO=1','-DBARB_SID=0','-DSFA2_NET=0','-I'+str(K),'-I'+str(UP),
 '-I'+str(O),'-I'+str(R),'-I'+str(R/'platform'),'-I'+str(R/'default/sfa')]
def tool(*args):
 p=subprocess.run(list(map(str,args)),cwd=O,capture_output=True,text=True)
 if p.returncode:print(p.stdout+p.stderr);p.check_returncode()
 return p.stdout
sources=[O/'kernel.s',K/'uzeboxCore.c',K/'controllers.s',K/'uzeboxVideoEngine.c',K/'spiram.s',
 O/'pff.c',K/'petitfatfs/diskio.c',O/'main.c',R/'platform/audio.c',V/'mixer/three.s',R/'platform/graphics_bus.s']
objects=[]
for i,source in enumerate(sources):
 obj=O/f'{i}.o';objects.append(obj)
 extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else []
 tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
elf=O/'Barbarian.elf';tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections',*objects,'-o',elf)
(O/'Barbarian.sym').write_text(tool('avr-nm','-n',elf))
(O/'Barbarian.lss').write_text(tool('avr-objdump','-d','-z',elf))
tool('avr-objcopy','-O','ihex','-R','.eeprom',elf,O/'diagnostic.hex')
(O/'gameinfo.properties').write_text('name=Barbarian SPI text diagnostic 4\nauthor=Lee Weber\nyear=2026\nspiram=2\n')
print(tool(R.parents[1]/'bin/packrom',O/'diagnostic.hex',O/'BARBDIAG.UZE',O/'gameinfo.properties'))
print(tool('avr-size','-C','--mcu=atmega644',elf))
print('Diagnostic:',O/'BARBDIAG.UZE')
(O/'build.json').write_text(json.dumps(dict(version=4,rom_sha256=hashlib.sha256((O/'BARBDIAG.UZE').read_bytes()).hexdigest()),indent=2)+'\n')
