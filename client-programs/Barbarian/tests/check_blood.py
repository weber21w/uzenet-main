"""Execute the real blood painter against an independent pixel/deposit oracle."""
from pathlib import Path
import ctypes,json,re,subprocess
from PIL import Image
R=Path(__file__).resolve().parents[1];O=R/'build/blood-check';O.mkdir(exist_ok=True)
meta=json.loads((R/'data/blood.json').read_text())
layout=json.loads((R/'data/spi-timelines.json').read_text())
raw=(R/'data/blood.raw').read_bytes()
assert meta['format']=='x8-y8-width5-height3'
assert meta['sword_repair_rows']==[32,60]
sword_rows=[offset+y-64 for offset in (38,54)
            for runs in meta['commands'][8*33:8*33+12] for x,y,n in runs]
assert min(sword_rows)==32 and max(sword_rows)+1==60
assert all(0<=x and x+n<=24 and 58<=y<70
           for runs in meta['commands'][8*33:8*33+12] for x,y,n in runs)
for i,rectangles in enumerate(meta['rectangles']):
    offset=meta['index_bytes']+int.from_bytes(raw[i*2:i*2+2],'little')
    assert raw[offset]==len(rectangles)
    for j,(x,y,w,h) in enumerate(rectangles):
        assert raw[offset+1+j*3:offset+4+j*3]==bytes((x&255,y,w|((h-1)<<5)))
        assert 0<=y and y+h<=118,'Byte-row clipping requires source rows below 118'
        if i<8*33 and i%33<32 and y<110:
            assert w in (2,4) and (h>1 or y==109)
    assert meta['commands'][i]==[[x,y+row,w] for x,y,w,h in rectangles for row in range(h)]
art=Image.open(R/'resources/gfx/decap1.png').convert('RGB')
clear=art.getpixel((0,0))
neck=32+min(y for y in range(art.height) for x in range(art.width) if art.getpixel((x,y))!=clear)
stride=meta['stride']
assert all(meta['commands'][v*stride][0][1]==neck for v in range(8)), 'Sprays must begin at the actual neck'
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',
                (R/'Barbarian.h').read_text(),re.S)[0]
prefix=r'''
#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
typedef int32_t s32;typedef uint32_t u32;
#define BARB_NOINLINE __attribute__((noinline))
#define BARB_SFX_DEATHFALL 4
#define BARB_SFX_DECAPITATED 5
#define BARB_SFX_LAUGH 16
static unsigned laughCalls;
static u8 laughActive;
static void BarbarianMixPlayChannel(s8 channel,u8 sample,s8 loops){assert(channel==5&&sample==16&&loops==0);laughCalls++;laughActive=1;}
#include "platform/audio.h"
u8 barbDeathBellFields,barbDeathBellRings;
void AudioHalt(s8 channel){assert(channel==4||channel==5);if(channel==4)barbDeathBellFields=barbDeathBellRings=0;else laughActive=0;}
#include "data/platform-layout.h"
static u8 ram[131072],barbLineBuf[107];static u16 back=BARB_FB_BYTES;
static u8 camera=13,barbScene;
static s16 walkPosition[2],motionY[2];static u8 walkValid;
static u16 referenceShift;
static u8 knockout;
static u16 readCalls,readBytes;static u8 maxRead;
static void BarbarianSpiReadBytes(uint32_t a,u8*p,u8 n){assert(n<=107&&a+n<=sizeof ram);readCalls++;readBytes+=n;if(n>maxRead)maxRead=n;memcpy(p,ram+a,n);}
static void BarbarianSpiWriteBytes(uint32_t a,const u8*p,u8 n){assert(n<=107&&a+n<=sizeof ram);memcpy(ram+a,p,n);}
#define BarbGraphicsRead BarbarianSpiReadBytes
static void BackgroundRead(u8 y,u8 start,u8 n){BarbarianSpiReadBytes(BARB_SPIVRAM_BG_CLEAN+(u16)y*BARB_FB_ROW_BYTES+start,barbLineBuf,n);}
static void BackgroundWrite(u8 y,u8 start,u8 n){
    memcpy(ram+BARB_SPIVRAM_BG_CLEAN+y*107+start,barbLineBuf,n);
}
static void copy_view(void){memcpy(ram+back,ram+BARB_SPIVRAM_BG_CLEAN,BARB_FB_BYTES);}
static s16 GridScreenX(s16 x){return (x-6)*16/3;}
static u8 BarbarianIsDecapHead(u8 state){return state==80||state==81;}
'''
driver=r'''
void init(void){
    laughCalls=0;laughActive=0;
    barbDeathBellFields=barbDeathBellRings=0;
    memset(ram,0,sizeof ram);
    for(u8 y=0;y<128;y++)for(u8 x=0;x<107;x++){
        uint32_t a=BARB_SPIVRAM_BG_CLEAN+y*107+x;
        ram[a]=((y*80+x-13)*17+0x45)&255;
    }
    memcpy(ram+BARB_BG_FLOOR_LEFT,ram+BARB_SPIVRAM_BG_CLEAN+110*107,856);
    memcpy(ram+BARB_RUNTIME_BASE+BARB_BLOOD_OFFSET,asset,sizeof asset);
    memcpy(ram+BARB_RUNTIME_BASE+BARB_FOREGROUND_OFFSET,foreground,sizeof foreground);
    bloodVictim=bloodNext=bloodVersion=0;bloodFrame=bloodTrailColumn=bloodHeadX=255;
    referenceShift=knockout=bloodBaseNext=bloodEffect=bloodY=walkValid=0;
}
void step(u8 victim,u16 age,u16 ref,s8 x,u8 facing){
    BarbarianState g={0},saved;
    g.frame=ref+age;g.temps=ref+age;g.reftemps=g.reftempsB=ref+referenceShift;g.xA=x;g.xB=x;
    g.sens=facing;if(victim==1)g.joueurA=knockout?78:80;if(victim==2)g.joueurB=knockout?79:81;
    saved=g;BloodUpdate(&g);assert(!memcmp(&g,&saved,sizeof g));
    copy_view();if(bloodVictim)BloodStamp(bloodFrame,0);
}
u8 *memory(void){return ram;}
u16 stampReads(u8 variant,u8 frame,u8 floor){
    bloodVariant=variant;bloodX=50;bloodY=bloodMirror=0;
    readCalls=readBytes=maxRead=0;BloodStamp(frame,floor);
    assert(maxRead<=12);return readCalls;
}
u16 stampBytes(void){return readBytes;}
u8 version(void){return bloodVersion;}
u8 bell(void){return barbDeathBellFields;}
u8 bells(void){return barbDeathBellRings;}
void drag(s16 x){BloodTrail(x);}
void shift(u16 amount){referenceShift=amount;}
void ko(u8 value){knockout=value;}
void headstep(u8 victim,u16 age,s16 headX,s16 headY,u8 football){
    BarbarianState g={0},saved;
    g.frame=g.temps=1000+age;g.reftemps=g.reftempsB=1000;g.xA=g.xB=18;g.sens=6;
    if(victim==1)g.joueurA=80;else g.joueurB=81;
    g.xSPRt=headX;g.ySPRt=headY;g.football=football;saved=g;
    BloodUpdate(&g);assert(!memcmp(&g,&saved,sizeof g));
}
u8 fx(u8 player,u8 state,u8 sang,u8 age,s16 headX,s16 headY,u8 pose,u8 draw){
    BarbarianState g={0},saved;
    g.temps=1000+age;g.frame=1000+age;g.reftemps=g.reftempsB=1000;
    g.xA=g.xB=18;g.sens=6;g.xSPRt=headX;g.ySPRt=headY;g.numerotete=pose;
    if(player==1){g.joueurA=state;g.sangA=sang;}else{g.joueurB=state;g.sangB=sang;}
    saved=g;BloodUpdate(&g);
    copy_view();if(bloodVictim)BloodStamp(bloodFrame,0);
    u8 active=BloodEffects(&g,draw);assert(!memcmp(&saved,&g,sizeof g));
    assert(!bloodY);return active;
}
void neckfx(u8 player,u8 state,s16 pixel,u8 facing,u8 phase,u8 draw){
    BarbarianState g={0},saved;g.frame=g.temps=1400+phase;g.reftemps=g.reftempsB=1000;
    g.xA=g.xB=18;g.sens=facing;g.gnome=1;g.xSPRt=321;g.xGNOME=17+phase%3;
    if(player==1)g.joueurA=state;else g.joueurB=state;
    walkPosition[player-1]=pixel*16;saved=g;BloodUpdate(&g);
    copy_view();if(bloodVictim)BloodStamp(bloodFrame,0);
    BloodEffects(&g,draw);assert(!memcmp(&g,&saved,sizeof g));
}
u8 smoothfx(u8 player,u8 state,s16 x,s16 y){
    walkValid=1;walkPosition[player-1]=x*16;motionY[player-1]=y*16;
    return fx(player,state,1,6,321,0,1,1);
}
u8 *boundsfx(u8 player,u8 state,u8 age,s16 x,s16 y,u8 facing){
    BarbarianState g={0},saved;g.temps=g.frame=1000+age;g.reftemps=g.reftempsB=1000;
    g.sens=facing;g.xSPRt=321;g.joueurA=g.joueurB=state;
    g.sangA=player!=2;g.sangB=player!=1;
    walkValid=1;walkPosition[0]=x*16;walkPosition[1]=(x+75)*16;
    motionY[0]=y*16;motionY[1]=(y-12)*16;
    saved=g;readCalls=0;BloodEffects(&g,2);
    assert(!memcmp(&g,&saved,sizeof g)&&!readCalls&&!bloodY);
    return bloodCommand;
}
void foregroundStamp(u8 scene,u8 variant,u8 frame,s16 origin,u8 mirror,u8 floor,s8 shiftY){
    barbScene=scene;bloodVariant=variant;bloodMirror=mirror;bloodX=origin-26;bloodY=shiftY;
    copy_view();readCalls=readBytes=maxRead=0;BloodStamp(frame,floor);
}
u16 foregroundReads(void){return readCalls;}

unsigned laughs(void){return laughCalls;}
u8 laughing(void){return laughActive;}
'''
code=prefix+state+f'\n#define BARB_SPR_DATA_SIZE {layout["pose_bytes"]}\n#define BARB_BLOOD_OFFSET {layout["blood_offset"]}\n'
code+=f'#define BARB_FOREGROUND_OFFSET {layout["foreground_offset"]}\n'
code+='static const u8 foreground[]={'+','.join(map(str,(R/'data/foreground.raw').read_bytes()))+'};\n'
code+='static const u8 asset[]={'+','.join(map(str,raw))+'};\n'
code+=(R/'platform/blood.inc').read_text()+driver
(O/'driver.c').write_text(code)
subprocess.run(['gcc','-std=c99','-O2','-shared','-fPIC','-I'+str(R),'-I'+str(R/'platform'),str(O/'driver.c'),'-o',str(O/'driver.so')],check=True)
lib=ctypes.CDLL(str(O/'driver.so'));lib.memory.restype=ctypes.POINTER(ctypes.c_ubyte)
lib.step.argtypes=[ctypes.c_uint8,ctypes.c_uint16,ctypes.c_uint16,ctypes.c_int8,ctypes.c_uint8]
def memory(a,n):
    assert a in (10240,20480) and n==10240
    base=13696 if a==10240 else 27392
    raw_mem=lib.memory()
    return b''.join(bytes(raw_mem[base+y*107+13:base+y*107+93]) for y in range(128))
original=bytes((i*17+0x45)&255 for i in range(10240))
lib.stampReads.restype=lib.stampBytes.restype=ctypes.c_uint16
batch_cases=old_reads=new_reads=0
lib.init()
for index,rectangles in enumerate(meta['rectangles']):
 for floor in (0,1):
    count=len(rectangles)
    calls=lib.stampReads(index//stride,index%stride,floor)
    assert calls==2+(count+3)//4,(index,floor,calls,count)
    assert lib.stampBytes()==3+3*count,(index,floor,'command bytes')
    old_reads+=2+count;new_reads+=calls;batch_cases+=1
def stamp(buf,runs,origin,mirror,floor):
    for x,y,n in runs:
        if (y>=110)!=floor:continue
        if mirror:x=-x-n
        x+=origin
        for p in range(max(0,x),min(160,x+n)):
            at=y*80+p//2
            buf[at]=(buf[at]&240)|3 if p&1 else (buf[at]&15)|48

def trail_stamp(buf,column,variant,mirror):
    # The painter samples the packed byte twelve pixels behind the neck.
    smear=buf[115*80+column-6]==0x33
    if smear or ((column^variant)&1)==0:
        kind=8 if smear else (variant^(column>>1))&7
        stamp(buf,meta['commands'][kind*stride+32],column*2,mirror,True)

cases=0
for variant in range(8):
 for victim in (1,2):
  for facing in (6,9):
   for x in (0,6,18,34,39):
    lib.init();ground=bytearray(original);origin=(int((x-6)*16/3)+13)&~1
    mirror=(victim==1 if facing==6 else victim==2)
    # xA==xB, so the deterministic variant is the reference clock's low bits.
    ref=1000+((variant-1000)&7)
    for frame in range(32):
        runs=meta['commands'][variant*stride+frame]
        stamp(ground,runs,origin,mirror,True)
        air=bytearray(ground);stamp(air,runs,origin,mirror,False)
        lib.step(victim,frame*6,ref,x,facing)
        assert memory(20480,10240)==ground,(variant,victim,facing,x,frame,'ground')
        assert memory(10240,10240)==air,(variant,victim,facing,x,frame,'air')
        cases+=1
    if 32<=origin<=128:assert ground!=original
    lib.step(victim,500,ref,x,facing);assert memory(20480,10240)==ground
    version=lib.version();lib.step(victim,600,ref,x,facing);assert lib.version()==version
    lib.shift(499);lib.step(victim,601,ref,x,facing)
    assert memory(20480,10240)==ground,'Reused gnome timer restarted blood'
    lib.shift(0)
    if x==18:
        base=bytearray(ground);lib.drag(origin);last=origin//2
        for p in range(origin+2,150,2):
            column=p//2
            trail_stamp(ground,column,variant,mirror)
            lib.drag(p);assert memory(20480,10240)==ground,('trail',variant,victim,facing,p)
        lib.drag(origin+12)
        expected_trail=bytearray(base)
        for column in range(last+1,origin//2+7):
            trail_stamp(expected_trail,column,variant,mirror)
        assert memory(20480,10240)==expected_trail,'Rewound drag retained future drops'
    # Roll back to an earlier death phase: only deposits already due may survive.
    lib.step(victim,18,ref,x,facing)
    expected=bytearray(original)
    for f in range(4):stamp(expected,meta['commands'][variant*stride+f],origin,mirror,True)
    assert memory(20480,10240)==expected
    lib.step(0,0,ref,x,facing);assert memory(20480,10240)==original
    lib.step(0,1,ref,x,facing);v=lib.version();lib.step(0,2,ref,x,facing);assert lib.version()==v

for variant in range(8):
 for victim in (1,2):
  for facing in (6,9):
    lib.init();ref=1000+((variant-1000)&7)
    lib.step(victim,18,ref,18,facing)
    lib.ko(1);lib.step(victim,19,ref,18,facing)
    assert memory(20480,10240)==original,'A corrected knockout retained the predicted decapitation'
    lib.ko(0);lib.step(victim,20,ref,18,facing);lib.step(victim,400,ref,18,facing)
    expected=bytearray(original);mirror=victim==1 if facing==6 else victim==2
    for f in range(32):stamp(expected,meta['commands'][variant*stride+f],76,mirror,True)
    assert memory(20480,10240)==expected,'A corrected decapitation did not rebuild its pool'
    lib.init();lib.ko(1);ref=1000+((variant-1000)&7);origin=76
    lib.step(victim,0,ref,18,facing);assert memory(20480,10240)==original
    lib.step(victim,400,ref,18,facing);assert memory(20480,10240)==original,'KO produced a decapitation pool'
    expected=bytearray(original);mirror=victim==1 if facing==6 else victim==2
    lib.drag(origin)
    for column in range(origin//2+1,75):
        trail_stamp(expected,column,variant,mirror)
        lib.drag(column*2);assert memory(20480,10240)==expected
    lib.drag(origin+12);expected=bytearray(original)
    for column in range(origin//2+1,origin//2+7):
        trail_stamp(expected,column,variant,mirror)
    assert memory(20480,10240)==expected,'KO rewind added a decapitation pool'
# The pool widens after collapse and has curved ends instead of a wide top bar.
for variant in range(8):
    widths=[]
    for frame in (12,16,20,25,30):
        pool=meta['commands'][variant*stride+frame][-7:]
        assert [y for x,y,n in pool]==list(range(111,118))
        assert pool[0][2]<pool[3][2] and pool[-1][2]<pool[3][2]
        widths.append(pool[3][2])
    assert widths==sorted(widths) and widths[-1]>widths[0]

fx_cases=0
bounds_cases=0
lib.boundsfx.argtypes=[ctypes.c_uint8,ctypes.c_uint8,ctypes.c_uint8,ctypes.c_int16,ctypes.c_int16,ctypes.c_uint8]
lib.boundsfx.restype=ctypes.POINTER(ctypes.c_uint8)
for player in (0,1,2):
 for state in (69,71,73,75):
  for x in (-80,-30,-13,0,1,21,150,200,240):
   for y in (-100,-40,-10,0,32,72,110,140):
    for frame in range(12):
     for facing in (6,9):
      box=list(lib.boundsfx(player,state,frame*2,x,y,facing)[:4])
      for who in (1,2) if not player else (player,):
       origin=((x+(75 if who==2 else 0)+13)&~1)+26
       attachment=y-(12 if who==2 else 0)+(38 if state in (69,71) else 54)
       mirror=who==2 if facing==6 else who==1
       for dx,dy,n in meta['commands'][8*stride+frame]:
        if mirror:dx=-dx-n
        lo=max(0,origin+dx);hi=min(214,origin+dx+n);row=attachment+dy-64
        if lo<hi and 24<=row<110:
         assert box[0]*2<=lo<hi<=box[1]*2 and box[2]<=row<box[3],(box,player,state,x,y,frame,facing)
      bounds_cases+=1
for player in (1,2):
 for state in (0,32,54,55,56,57,69,71,73,75,78,79):
  for sang in (0,1):
   for age in (0,2,8,16,22,24,40):
    lib.init();active=lib.fx(player,state,sang,age,321,0,1,0)
    base=bytearray(memory(10240,10240));expected=bytearray(base)
    wanted=sang and state in (69,71,73,75,78,79) and age<24
    assert active==((1<<player) if wanted else 0),(player,state,sang,age,active)
    if wanted:
        y=70 if state in (69,71) else 86
        runs=[(x,py+y-64,n) for x,py,n in meta['commands'][8*stride+age//2]]
        stamp(expected,runs,76,(player==2)^(state in (78,79)),False)
    lib.fx(player,state,sang,age,321,0,1,1)
    assert memory(10240,10240)==expected,('sword',player,state,sang,age)
    fx_cases+=1
for player in (1,2):
 for headX in (-30,40,144,319,320):
  for headY in (70,111,135,159,180,200):
   for pose in range(1,7):
    for age in (0,6,14,23):
     lib.init();active=lib.fx(player,80,0,age,headX,headY,pose,0)
     base=bytearray(memory(10240,10240));expected=bytearray(base)
     wanted=headX<320 and 24<=headY-60<110
     assert bool(active)==wanted
     if wanted:
        frame=12+(((1000+age)>>1)&7)+(8 if pose==3 else 0)
        runs=[(x,y+headY-124,n) for x,y,n in meta['commands'][8*stride+frame]]
        stamp(expected,runs,(int((headX-40)*2/3)+4)&~1,False,False)
     lib.fx(player,80,0,age,headX,headY,pose,1)
     assert memory(10240,10240)==expected,('head',player,headX,headY,pose,age)
     # Effects derive from the corrected state rather than lingering queues.
     lib.fx(player,0,0,age,321,0,1,1)
     assert memory(10240,10240)==original
     fx_cases+=1
assert len({tuple(tuple(r) for f in meta['commands'][v*stride:v*stride+32] for r in f) for v in range(8)})==8
for player in (1,2):
 for state in range(78,82):
  for facing in (6,9):
   for pixel in (-15,32,80,151,165):
    for phase in range(8):
     lib.init();lib.neckfx(player,state,pixel,facing,phase,0)
     expected=bytearray(memory(10240,10240));ground=memory(20480,10240)
     mirror=player==1 if facing==6 else player==2
     origin=(pixel+(36 if mirror else -9))&~1
     runs=[(x,y+41,n) for x,y,n in meta['commands'][8*stride+28+((((1400+phase)>>1)^(17+phase%3))&3)]]
     assert len(runs) in (6,8) and all(-6<=x<=4 and n==2 and 105<=y<=111 for x,y,n in runs)
     stamp(expected,runs,origin,mirror,False)
     lib.neckfx(player,state,pixel,facing,phase,1)
     assert memory(10240,10240)==expected,('neck',player,state,facing,pixel,phase)
     assert memory(20480,10240)==ground,'Airborne neck drip changed persistent floor'
     fx_cases+=1
pool_cases=0
for player in (1,2):
 for state in (69,71,73,75):
  for x in (-8,21,70,150):
   for y in (16,24,32,40):
    lib.init();assert lib.smoothfx(player,state,x,y)
    expected=bytearray(original);height=y+(38 if state in (69,71) else 54)
    runs=[(px,py+height-64,n) for px,py,n in meta['commands'][8*stride+3]]
    stamp(expected,runs,(x+13)&~1,player==2,False)
    assert memory(10240,10240)==expected,'Wound did not follow displayed body position'
    assert memory(20480,10240)==original
    fx_cases+=1
lib.headstep.argtypes=[ctypes.c_uint8,ctypes.c_uint16,ctypes.c_int16,ctypes.c_int16,ctypes.c_uint8]
for victim in (1,2):
 for head_x in (-120,0,33,34,40,144,270,273,274,319,321):
    lib.init();lib.headstep(victim,48,head_x,166,0)
    before=bytearray(memory(20480,10240))
    lib.headstep(victim,60,head_x,171,0)
    # Independently bake the body's next two masks before the head's pool.
    for frame in (9,10):stamp(before,meta['commands'][0*stride+frame],76,victim==1,True)
    if 34<=head_x<274:
        center=(int((head_x-40)*2/3)+4)&~1
        stamp(before,meta['commands'][8*stride+32],center,False,True)
    assert memory(20480,10240)==before,('resting head pool',victim,head_x)
    lib.headstep(victim,61,head_x+16,160,1)
    assert memory(20480,10240)==before,'Kicked head removed its original pool'
    lib.drag(100);lib.drag(120);lib.drag(100)
    assert memory(20480,10240)==before,'Trail rewind lost the head pool'
    lib.headstep(victim,24,head_x,132,0)
    expected=bytearray(original)
    for frame in range(5):stamp(expected,meta['commands'][frame],76,victim==1,True)
    assert memory(20480,10240)==expected,'Pre-landing rewind retained the pool'
    lib.step(0,0,1000,18,6)
    assert memory(20480,10240)==original,'New battle retained the head pool'
    pool_cases+=1
# Read original GIF alpha independently of the generated packed contours.
fg_edges=[]
for scene in ('plaine','foret','trone','arene','arene'):
    left=Image.open(R/f'reference/amiga-assets/foreground/{scene}ARBREG.gif').convert('RGBA')
    right=Image.open(R/f'reference/amiga-assets/foreground/{scene}ARBRED.gif').convert('RGBA')
    fg_edges.append([(max(x for x in range(32) if left.getpixel((x*3//2,y))[3])+1,
        min(x for x in range(182,214) if right.getpixel((x*3//2-272,y))[3])) for y in range(80)])
lib.foregroundStamp.argtypes=[ctypes.c_uint8,ctypes.c_uint8,ctypes.c_uint8,ctypes.c_int16,ctypes.c_uint8,ctypes.c_uint8,ctypes.c_int8]
lib.foregroundReads.restype=ctypes.c_uint16
foreground_cases=foreground_lookups=0
for scene in range(1,6):
 for index,rectangles in enumerate(meta['rectangles']):
  for mirror in (0,1):
   for floor in (0,1):
    for side in (0,1):
     origin=(18+index%30) if not side else (170+index%28)
     shiftY=(-128,-40,-16,0,32,127)[(index+scene+mirror+side)%6]
     lib.init();before=bytes(lib.memory()[27392:27392+13696]);expected=bytearray(before);lookups=0
     for x,y,w,h in rectangles:
      if mirror:x=-x-w
      x+=origin;end=min(214,x+w);x=max(0,x)
      if x>=end:continue
      lo=x//2;hi=lo+(end-x)//2
      for row in range(h):
       dy=y+shiftY+row
       if not 24<=dy<118 or (dy>=110)!=bool(floor):continue
       l,r=lo,hi
       if (lo<20 or hi>88) and 32<=dy<112:
        lookups+=1;edge_l,edge_r=fg_edges[scene-1][dy-32]
        l=max(l,(edge_l+1)//2);r=min(r,edge_r//2)
       if l<r:expected[dy*107+l:dy*107+r]=bytes([0x33])*(r-l)
     lib.foregroundStamp(scene,index//stride,index%stride,origin,mirror,floor,shiftY)
     base=27392 if floor else 13696
     assert bytes(lib.memory()[base:base+13696])==expected,('Foreground blood',scene,index,mirror,floor,side,shiftY)
     assert lib.foregroundReads()==2+(len(rectangles)+3)//4+lookups,('Foreground lookup count',scene,index,lookups)
     foreground_lookups+=lookups;foreground_cases+=1
# Interior blood must retain the old command-only SPI traffic.
for scene in range(1,6):
 for index,rectangles in enumerate(meta['rectangles']):
    lib.init();lib.foregroundStamp(scene,index//stride,index%stride,107,0,0,0)
    assert lib.foregroundReads()==2+(len(rectangles)+3)//4,'Interior blood read a foreground contour'
lib.bell.restype=lib.bells.restype=ctypes.c_uint8
lib.init();lib.step(1,0,1000,18,6)
assert lib.bell()==95 and lib.bells()==8,'Corrected recent decapitation lost its bell cue'
assert lib.laughs()==1,'Defeat did not play an immediate laugh'
lib.step(1,1,1000,18,6);assert lib.laughs()==1,'Corpse restarted laugh'
lib.step(0,1,1000,18,6)
assert lib.bell()==lib.bells()==0,'Undone predicted death retained delayed bells'
assert lib.laughing()==0,'Undone death retained its laugh'
lib.init();lib.ko(1);lib.step(1,0,1000,18,6)
assert lib.bell()==86 and lib.bells()==8
lib.init();lib.step(1,30,1000,18,6)
assert lib.bell()==lib.bells()==0,'Old corpse restarted the death soundtrack'
report=dict(passed=True,pixel_cases=cases,variants=8,mirrored=True,clips_both_edges=True,
            foreground_cases=foreground_cases,foreground_lookups=foreground_lookups,
            foreground_occlusion=True,foreground_oracle='Original GIF alpha',interior_foreground_reads=0,
            foreground_byte_alignment=True,source_rows_below_118=True,
            bounds_cases=bounds_cases,bounds_generation_without_spi=True,
            batch_cases=batch_cases,command_reads_before=old_reads,command_reads_after=new_reads,
            maximum_command_transfer=12,sword_command_reads_before=6,sword_command_reads_after=3,
            gameplay_immutable=True,rewind_restores_ground=True,settled_background_persists=True,
            late_pool_ticks=[96,180],rounded_pool=True,effect_cases=fx_cases,emitter_ownership=True,sword_only=True,
            head_drips=True,bounce_splash=True,head_pool=True,head_pool_cases=pool_cases,
            smoothed_wound_attachment=True,multirow_airborne_droplets=True,compact_rectangle_format=True,
            neck_emitter=True,drag_trail=True,knockout_trails=True,shared_timer_safe=True,sword_repair_band=[32,60],spi_bytes=len(raw))
(R/'build/blood-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
