#!/usr/bin/env python3
"""Actual co-op journal/preview/snapshot routines in two independent C worlds.

Deliberately lose RUN delivery after either side commits, transfer the most
advanced snapshot, change seats, and replay the local journal. No board state is
fabricated by the transport; every mutation passes through the real commands.
"""
import ast,os,re,subprocess,tempfile
from pathlib import Path
from coop_fixture import declaration
ROOT=Path(__file__).resolve().parents[1]
tree=ast.parse((ROOT/'tests/test_board.py').read_text());nodes=[]
for n in tree.body:
    if isinstance(n,ast.With):break
    nodes.append(n)
ns={'__file__':str(ROOT/'tests/test_board.py')};exec(compile(ast.Module(body=nodes,type_ignores=[]),'board-fixture','exec'),ns)
main=(ROOT/'main.c').read_text();network=(ROOT/'network/uzesweeper_net.inc').read_text()
def function(name):
    ns['source']=network
    if name=='MenuResetLabel':return re.search(r'static const char \*MenuResetLabel\(void\)\{.*?\n\}',network,re.S).group()
    return ns['function'](name)
state=re.search(r'typedef struct \{[^}]+\} SweeperNetwork;',network).group()
constants=network[network.index('#define NET_QUEUE'):network.index('typedef struct')]
prelude=ns['prelude'].replace('static void NetworkPoll(void){polls++;}','static void NetworkPoll(void);').replace('static uint16_t safeRemaining;','static uint16_t safeRemaining;\nstatic uint8_t numflags;')
prelude=re.sub(r'static void CoopCredit\(uint8_t kind,uint8_t actor\)\{[^}]*\}', '', prelude)
prelude+='''
#include "un_pad.h"
#define MARKS 16
#define SOUND 8
#define GUIOPEN 32
#define MINERED 11
#define MINEX 12
#define MAXWIDTH 30
#define MAXHEIGHT 20
#define MINMINES 10
#define MAXMINES 99
#define PSTR(s) s
#define PROGMEM
static uint8_t skill=1,customwidth=14,customheight=10,custommines=25;
static int seconds;
static unsigned restarts,generations,revealCalls;
static bool menuDirty;static uint8_t menuPage;
static uint16_t clockNow=100;
static uint16_t GetVsyncCounter(void){return clockNow;}
static void ClampCustomSettings(void){}
static uint8_t painted[30][20];
static void PaintGrid(uint8_t x,uint8_t y,uint8_t v){assert(x<fwidth&&y<fheight);painted[x][y]=v;}
static void DrawMineCount(void){}
static void DrawFace(uint8_t x,uint8_t y,uint8_t f){(void)x;(void)y;(void)f;}
static void NetworkPreviewUpdate(void);
static void NetworkPreviewReset(void);
static void NetworkHint(void){}
static void ApplyMusicSelection(void){}
static void NetworkSyncUpdate(uint16_t f){(void)f;}
static char resultTitle[24];static int resultRows[28];
static void print(int x,int y,const char *s){if(x==7&&y==10)snprintf(resultTitle,sizeof resultTitle,"%s",s);}
static void printnum(uint8_t x,uint8_t y,int n,bool z){(void)x;(void)z;if(y<28)resultRows[y]=n;}
'''+constants+state+declaration(network)+re.search(r'typedef struct \{[^}]+\} PlayerInputState;',main).group()+'''
static SweeperNetwork net;
static void NewGame(void){
 restarts++;memset(viewfield,0,sizeof viewfield);memset(field,0,sizeof field);
 flags&=~(STARTED|LOST|WON);safeRemaining=fwidth*fheight-nummines;numflags=0;seconds=0;openingCandidate.valid=false;
}
static uint16_t NetworkPointer(void){return NET_VALID;}
#define CURSOR_WHITE 0
#define CURSOR_RED 1
#define CURSOR_BLUE 2
static PlayerInputState players[2];static uint8_t soloPort;
static struct {uint8_t x,y,tile;bool hidden;} sprites[2];
static void SetCursorSprite(uint8_t i,uint8_t x,uint8_t y,uint8_t tile){sprites[i].x=x;sprites[i].y=y;sprites[i].tile=tile;sprites[i].hidden=false;}
static void HideCursorSprite(uint8_t i){sprites[i].hidden=true;}
static uint16_t words[128],length,position;
static bool receiving;
static uint16_t NetworkShared(uint16_t value,uint8_t source){
 assert(source<2);if(receiving){assert(position<length);return words[position++];}
 assert(length<128);words[length++]=value;return value;
}
'''
ns['source']=main
board='\n'.join(ns['function'](n) for n in ['SetGrid','GetGrid','SetViewGrid','GetViewGrid','GetVidGrid','SetVidGrid','BoardRandom','InitField','CheckVictory','FloodFill','ChordCell','RevealCell','MarkCell'])
board=board.replace('memset(field,0x11,sizeof(field));','generations++;memset(field,0x11,sizeof(field));')
board=re.sub(r'(static void RevealCell\([^;]*?\)\{)',r'\1 revealCalls++;',board)
actual=function('CoopCredit')+board+function('SequenceNewer')+function('NetworkEnqueue')+(ROOT/'network/uzesweeper_preview.inc').read_text()+function('NetworkFlagIntent')+function('NetworkRestart')+function('NetworkApplyCommands')+function('NetworkApply')+function('NetworkCellKind')+function('NetworkSnapshot')+function('NetworkSample')+function('NetworkSource')+function('DrawNetworkCursors')+function('MenuCoopResults')+function('MenuResetLabel')
# Keep the old independent flood/chord model; marking now sets an explicit intent.
model=(ROOT/'tests/network_preview_oracle.inc').read_text()
test=r'''
static bool inject;
static uint16_t injected;
static void NetworkPoll(void){polls++;if(inject){inject=false;NetworkEnqueue(injected);NetworkPreviewUpdate();}}
static uint16_t command(unsigned action,unsigned x,unsigned y,unsigned target){return 0x8000|(target<<13)|(action<<10)|(y<<5)|x;}
static void reset(unsigned seed,unsigned seat){
 generations=0;
 memset(&net,0,sizeof net);memset(&coop,0,sizeof coop);memset(viewfield,0,sizeof viewfield);memset(field,0,sizeof field);
 memset(&openingCandidate,0,sizeof openingCandidate);NetworkPreviewReset();memset(painted,0,sizeof painted);
 onlineActive=true;fwidth=30;fheight=20;nummines=99;numflags=0;safeRemaining=501;
 flags=BIGFIELD|MARKS|STARTED;boardAffectedMask=0;boardRandom=net.seed=seed;net.seat=seat;net.playing=true;
 coop.session=1234;coop.origin=seat;coop.map[1]=1;InitField(0,0);inject=false;dead=false;
}
static void verify_model(void){
 unsigned marked=0;
 for(unsigned x=0;x<fwidth;x++)for(unsigned y=0;y<fheight;y++){
  assert(PreviewVisible(x,y)==model[x][y]);assert(painted[x][y]==model[x][y]);marked+=model[x][y]==FLAG;
 }
 assert(NetworkPreviewFlagCount()==(int)marked);assert(preview.lost==dead);
}
static void prediction(unsigned seed){
 reset(seed,0);RevealCell(0,0,0);if(flags&(LOST|WON))return;
 for(unsigned x=0;x<30;x++)for(unsigned y=0;y<20;y++)painted[x][y]=model[x][y]=GetViewGrid(x,y);
 uint8_t auth[300],mines[300];memcpy(auth,viewfield,300);memcpy(mines,field,300);
 uint16_t remain=safeRemaining;uint32_t random=boardRandom;uint8_t state=flags,marks=numflags;
 for(unsigned i=0;i<9;i++){
  uint16_t c=command(1+(seed+i)%3,(seed*7+i*11)%30,(seed/3+i*13)%20,i%3);
  if(((c>>10)&7)!=NET_MARK)c&=~0x6000u;
  NetworkEnqueue(c);if(!i)(void)NetworkSample();
  model_command(c);NetworkPreviewUpdate();verify_model();
 }
 NetworkEnqueue(command(NET_MARK,29,19,0));assert(net.overflow&&net.count==8);
 net.previewRebase=true;NetworkPreviewUpdate();verify_model();
 assert(!memcmp(auth,viewfield,300)&&!memcmp(mines,field,300)&&remain==safeRemaining&&boardRandom==random&&flags==state&&numflags==marks);
 // Reconnection keeps local prediction active even while UART cleanup reports a fault.
 coop.recovering=true;net.failed=true;net.previewRebase=true;NetworkPreviewUpdate();verify_model();
}
typedef struct {
 uint8_t field[15][20],view[15][20],flags,marks,affected;
 uint16_t safe;uint32_t random;int seconds;
 SweeperNetwork net;
 __typeof__(coop) coop;
} World;
static World worlds[2];
static void save(unsigned i){World *w=worlds+i;memcpy(w->field,field,300);memcpy(w->view,viewfield,300);w->flags=flags;w->marks=numflags;w->affected=boardAffectedMask;w->safe=safeRemaining;w->random=boardRandom;w->seconds=seconds;w->net=net;w->coop=coop;}
static void load(unsigned i){World *w=worlds+i;memcpy(field,w->field,300);memcpy(viewfield,w->view,300);flags=w->flags;numflags=w->marks;boardAffectedMask=w->affected;safeRemaining=w->safe;boardRandom=w->random;seconds=w->seconds;net=w->net;coop=w->coop;NetworkPreviewReset();}
static void equal(void){assert(!memcmp(worlds[0].field,worlds[1].field,300));assert(!memcmp(worlds[0].view,worlds[1].view,300));assert(worlds[0].marks==worlds[1].marks&&worlds[0].safe==worlds[1].safe);assert(!memcmp(&worlds[0].coop.shared,&worlds[1].coop.shared,sizeof coop.shared));}
static void frame(unsigned deliver){
 uint16_t inputs[2];
 for(unsigned i=0;i<2;i++){load(i);inputs[net.seat]=NetworkSample();save(i);}
 for(unsigned i=0;i<2;i++)if(deliver&(1u<<i)){load(i);NetworkApply(inputs);save(i);}
}
static void enqueue(unsigned i,uint16_t c){load(i);NetworkEnqueue(c);save(i);}
static uint8_t cell(unsigned actor,unsigned x,unsigned y){load(actor);return GetViewGrid(x,y);}
static void handoff(unsigned sourceActor,bool swap){
 unsigned other=sourceActor^1u;uint16_t lo[2],hi[2],who[2],steps[2];
 for(unsigned i=0;i<2;i++){
  load(i);if(swap){net.seat^=1;coop.map[0]^=1;coop.map[1]^=1;}
  lo[net.seat]=coop.session;hi[net.seat]=coop.session>>16;who[net.seat]=coop.origin;steps[net.seat]=coop.shared.step;save(i);
 }
 if(worlds[0].coop.shared.step==worlds[1].coop.shared.step)sourceActor=worlds[0].net.seat==0?0:1;
 unsigned otherActor=sourceActor^1u;other=otherActor;
 unsigned source=worlds[sourceActor].net.seat;
 for(unsigned i=0;i<2;i++){load(i);coop.recovering=true;unsigned selected=NetworkSource(lo,hi,who,steps,0,999);assert(selected==source&&!net.failed);save(i);}
 load(sourceActor);receiving=false;length=position=0;NetworkSnapshot(source);save(sourceActor);
 load(other);receiving=true;position=0;NetworkSnapshot(source);assert(position==length&&!net.failed);save(other);
 for(unsigned i=0;i<2;i++){load(i);coop.recovering=false;coop.header=false;net.playing=true;save(i);}
 equal();
}
static void journal(unsigned seed,unsigned dropActor,bool swap){
 for(unsigned i=0;i<2;i++){reset(seed,i);save(i);}
 uint16_t mark=command(NET_MARK,8,8,0);
 enqueue(0,mark);enqueue(1,mark);frame(3);frame(3);equal();
 assert(cell(0,8,8)==FLAG&&numflags==1);assert(worlds[0].coop.shared.marks[0]==1&&worlds[0].coop.shared.marks[1]==0);
 // Duplicated RUNs and repeated headers/payloads must never turn FLAG into QUESTION.
 for(unsigned i=0;i<2;i++){load(i);uint16_t both[2]={mark,mark};NetworkApply(both);NetworkApply(both);save(i);}equal();assert(cell(0,8,8)==FLAG);
 enqueue(0,command(NET_MARK,8,8,1));enqueue(1,command(NET_MARK,8,8,1));frame(3);frame(3);equal();assert(cell(0,8,8)==QUESTION&&numflags==0);
 unsigned actor=dropActor;unsigned tx=9,ty=8;uint8_t wanted=FLAG;
 if(seed&1u){
  load(actor);for(unsigned y=8;y<20;y++)for(unsigned x=11;x<30;x++)if(GetGrid(x,y)>=2&&GetGrid(x,y)<=9){tx=x;ty=y;goto target;}
  assert(0);
 target:wanted=GetGrid(tx,ty);
 }
 uint16_t action=command((seed&1u)?NET_REVEAL:NET_MARK,tx,ty,0);enqueue(actor,action);frame(3);
 frame(1u<<(dropActor^1u)); // One AVR misses its committed RUN, retaining its local journal.
 assert(worlds[dropActor].coop.pendingId && cell(dropActor,tx,ty)==OPEN && cell(dropActor^1u,tx,ty)==wanted);
 unsigned calls=revealCalls;
 handoff(dropActor^1u,swap);frame(3);frame(3);equal();assert(cell(0,tx,ty)==wanted&&numflags==((seed&1u)?0:1));
 assert(revealCalls==calls);
 assert(!worlds[0].coop.pendingId&&!worlds[1].coop.pendingId);
 // No endpoint received this payload: snapshot cannot acknowledge it, so replay it once.
 enqueue(actor,command(NET_MARK,10,8,0));frame(3);frame(0);handoff(0,false);frame(3);frame(3);equal();assert(cell(0,10,8)==FLAG&&numflags==((seed&1u)?1:2));
 // Cancelled reset and repeated requests from the same origin cannot reset an active field.
 enqueue(0,NET_ACTION(NET_NEW)|1);frame(3);frame(3);equal();assert(worlds[0].flags&STARTED);
 enqueue(0,NET_ACTION(NET_NEW)|1);frame(3);frame(3);equal();assert(worlds[0].flags&STARTED);
 enqueue(1,NET_ACTION(NET_NEW)|512);frame(3);frame(3);equal();assert(!worlds[0].coop.shared.reset);
 enqueue(0,NET_ACTION(NET_NEW)|1);frame(3);frame(3);
 enqueue(1,NET_ACTION(NET_NEW)|1);enqueue(1,command(NET_MARK,20,19,0));frame(3);frame(1);
 handoff(0,false);frame(3);equal();assert(!worlds[1].net.count&&!worlds[1].coop.pendingId);
 assert(!(worlds[0].flags&STARTED)&&worlds[0].coop.shared.round==1);
 assert(!worlds[0].marks&&!worlds[0].coop.shared.reveals[0]&&!worlds[0].coop.shared.marks[0]);
}
static void cached(unsigned seed){
 reset(seed,0);flags&=~STARTED;boardRandom=seed;generations=0;
 uint16_t reveal=command(NET_REVEAL,15,10,0);NetworkEnqueue(reveal);(void)NetworkSample();
 NetworkPreviewUpdate();assert(generations==1&&openingCandidate.valid&&boardRandom==seed);
 uint32_t after=openingCandidate.after;
 uint16_t header[2]={0x6001,0};NetworkApply(header);
 assert(generations==1&&openingCandidate.valid&&boardRandom==seed);
 inject=true;injected=command(NET_MARK,29,19,0);
 uint16_t payload[2]={reveal,0};NetworkApply(payload);
 assert(generations==1&&!openingCandidate.valid&&boardRandom==after&&net.firstCell==((10<<5)|15));
 assert(net.count==1&&GetViewGrid(29,19)!=FLAG&&!coop.pendingId);
}
static void presentation(void){
 reset(123,0);uint16_t h[2]={0,0x6001},p[2]={0,command(NET_MARK,9,8,0)};
 NetworkApply(h);NetworkApply(p);assert(coop.flash==(NET_VALID|(8<<5)|9));
 net.cursor[1]=NET_VALID|(3<<5)|2;DrawNetworkCursors();
 assert(sprites[1].tile==CURSOR_WHITE&&sprites[1].x==8+9*8+4);
 clockNow+=24;DrawNetworkCursors();assert(sprites[1].tile==CURSOR_BLUE&&sprites[1].x==8+2*8+4);
 coop.map[0]=1;coop.map[1]=0;coop.shared.reveals[0]=12;coop.shared.reveals[1]=34;
 coop.shared.marks[0]=5;coop.shared.marks[1]=6;seconds=123;flags|=WON;MenuCoopResults();
 assert(!strcmp(resultTitle,"WIN")&&resultRows[12]==123);
 assert(resultRows[14]==34&&resultRows[15]==12&&resultRows[17]==6&&resultRows[18]==5);
 coop.origin=0;coop.shared.reset=1;assert(!strcmp(MenuResetLabel(),"RESET PENDING"));
 coop.origin=1;assert(!strcmp(MenuResetLabel(),"ACCEPT RESET"));
}
static void local_scores(void){
 reset(123,0);onlineActive=false;CoopCredit(3,0);CoopCredit(2,1);
 flags|=STARTED;InitField(0,0);RevealCell(0,0,1);assert(coop.shared.reveals[1]>0&&!coop.shared.reveals[0]);
 uint16_t before=coop.shared.reveals[1];RevealCell(0,0,1);assert(coop.shared.reveals[1]==before);
 for(unsigned y=0;y<20;y++)for(unsigned x=0;x<30;x++)if(GetViewGrid(x,y)==OPEN){MarkCell(x,y,0);goto marked;}
 assert(0);
 marked:assert(coop.shared.marks[0]==1);CoopCredit(3,0);assert(!coop.shared.reveals[1]&&!coop.shared.marks[0]);
}
static void wrong_session(void){
 reset(123,0);coop.session=0;
 uint16_t freshLo[2]={0,1234},freshHi[2]={0,0},freshWho[2]={0,0},freshStep[2]={0,17};
 assert(NetworkSource(freshLo,freshHi,freshWho,freshStep,0,999)==1);
 assert(!net.failed&&coop.session==1234&&coop.origin==1&&coop.map[1]==0);
 // A snapshot may already contain the in-flight action while its local
 // journal still awaits acknowledgement. Never preview that action twice.
 reset(123,0);coop.pending=command(NET_MARK,3,3,0);coop.pendingId=1;coop.shared.ack[0]=1;
 net.previewDirty=net.previewRebase=true;NetworkPreviewUpdate();
 assert(PreviewVisible(3,3)==OPEN&&!preview.active);
 reset(123,0);coop.recovering=true;coop.pendingId=7;coop.pending=command(NET_REVEAL,3,3,0);
 uint16_t lo[2]={1234,5678},hi[2]={0,0},who[2]={0,1},step[2]={4,5};
 NetworkSource(lo,hi,who,step,0,999);
 assert(net.failed&&coop.session==1234&&coop.pendingId==7&&coop.pending==command(NET_REVEAL,3,3,0));
 reset(123,0);coop.next=8191;coop.shared.ack[0]=8190;
 NetworkEnqueue(command(NET_MARK,3,3,0));uint16_t both[2]={NetworkSample(),0};assert((both[0]&8191)==1);
 NetworkApply(both);both[0]=NetworkSample();NetworkApply(both);assert(coop.shared.ack[0]==1&&GetViewGrid(3,3)==FLAG);
 NetworkApply(both);assert(coop.shared.marks[0]==1);
}
int main(void){
 for(unsigned d=0;d<8192;d++)assert(SequenceNewer((8190u+d)&8191u,8190)==(d>0&&d<4096));
 presentation();wrong_session();local_scores();
 for(unsigned seed=1;seed<=2000;seed++)prediction(seed);
 for(unsigned seed=1;seed<=300;seed++)cached(seed);
 for(unsigned seed=1;seed<=100;seed++)for(unsigned missing=0;missing<2;missing++)for(unsigned swap=0;swap<2;swap++)journal(seed,missing,swap);
 assert(SequenceNewer(1,8191)&&!SequenceNewer(8191,1)&&!SequenceNewer(5,5));
 puts("PASS: 2000 independent preview models; 300 cached/protected openings with reentrant input; 400 two-world journals with simultaneous intent flags, duplicate RUN/header/payload, lost committed replies, latest snapshots, seat swaps, unacknowledged replay, reset approval/decline, and RAM counters");
}
'''
with tempfile.TemporaryDirectory(prefix='uzesweeper-coop-') as td:
    src=Path(td)/'coop.c';src.write_text(prelude+actual+model+test)
    for capacity in (108,4):
        exe=Path(td)/f'coop-{capacity}'
        subprocess.run(['cc','-std=gnu99','-O1','-g','-fsanitize=address,undefined',f'-DFLOOD_SEARCH_CAPACITY={capacity}','-I'+str(ROOT/'network/vendor'),str(src),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'))
