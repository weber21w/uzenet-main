#include "../Soccer/Engine.h"
#include "Baseball.h"
#include <string.h>
Baseball baseball;
static const uint8_t bx[5] PROGMEM={128,176,128,80,128},by[5] PROGMEM={224,176,128,176,224};
static const uint8_t fx[9] PROGMEM={128,102,151,74,182,52,128,204,128},fy[9] PROGMEM={188,144,144,169,169,80,55,80,235};
static int16_t distance(int16_t x,int16_t y){return mabs(x)+mabs(y);}
uint8_t Baseball::seat(uint8_t team,uint8_t role){
 if(engine.teams[team].controllerType==Team::ComputerPlayer)return 255;
 uint8_t first=255;
 for(uint8_t i=0;i<engine.sessionPlayers;++i)if(engine.seatTeam(i)==team){if(first==255)first=i;if(!role--)return i;}
 return 255;
}
uint16_t Baseball::input(uint8_t team,uint8_t role,bool edge){uint8_t s=seat(team,role);return s==255?0:edge?Platform.readInputDown(s):Platform.readInput(s);}
void Baseball::point(uint16_t path,int16_t& x,int16_t& y){
 uint8_t base=path>>8,part=path&255;if(base>=4){x=128;y=224;return;}
 int16_t ax=pgm_read_byte(bx+base),ay=pgm_read_byte(by+base);
 x=ax+((int16_t(pgm_read_byte(bx+base+1))-ax)*part)/256;y=ay+((int16_t(pgm_read_byte(by+base+1))-ay)*part)/256;
}
void Baseball::reset(){
 memset(this,0,sizeof *this);engine.teams[0].score=engine.teams[1].score=0;
 for(uint8_t t=0;t<2;++t){memset(engine.teams[t].stats,0,4);engine.teams[t].possession=0;}
 engine.frameCount=0;engine.ball=Ball();engine.camera=Camera();
 for(uint8_t n=0;n<11;++n){engine.people[n]=Person();engine.people[n].index=n;}
 engine.match.regenerateScoreText();ready();
}
void Baseball::ready(){
 phase=Ready;closeUp=1;ticks=0;active=forced=0;aim=aimY=batX=batY=bend=0;wind=swingTick=0;owner=0;throwBase=0;swing=0;selected[0]=0;selected[1]=1;
 for(uint8_t n=0;n<9;++n){Person& p=engine.people[n];p.x=pgm_read_byte(fx+n);p.y=pgm_read_byte(fy+n);p.team=batting()^1;p.displayFrame=n==8?9:0;}
 engine.ball.x=128;engine.ball.y=188;engine.ball.z=0;
 engine.camera.x=60;engine.camera.y=166;
 message=PSTR("PLAY BALL");messageTicks=30;
}
// Throw with the wind-up built so far: longer is faster, too long is wild.
void Baseball::pitch(uint8_t type){
 phase=Pitch;ticks=0;pitchKind=type;pitchLength=type==2?46:type==1?40:32;
 if(wind<20)pitchLength+=(20-wind)/2;
 if(wind>=18 && wind<=22)pitchLength-=2;
 else if(wind>22){
  uint8_t wild=wind-22;
  aim=max(-18,min(18,aim+random(2*wild+1)-wild));aimY=max(-18,min(18,aimY+random(2*wild+1)-wild));
 }
 if(engine.settings.difficulty && seat(batting()^1,0)==255)pitchLength-=3;
 owner=255;Platform.playSound(Sounds::kick);
}
void Baseball::finish(const char* text){phase=Dead;ticks=0;message=text;messageTicks=60;Platform.playSound(Sounds::whistle);}
void Baseball::end(){phase=Over;engine.gameState=GameState_Results;engine.readyMask=engine.lobbySelection=0;engine.match.regenerateScoreText();
 // Each console hears its own side's result; two local players share the fanfare.
 uint8_t mine=Platform.mode==UzeboxPlatform::Solo?0:engine.seatTeam(Platform.localSeat);
 bool lost=Platform.mode!=UzeboxPlatform::LocalTwo && engine.teams[mine].score<engine.teams[mine^1].score;
 Platform.playSound(lost?Sounds::lose:Sounds::win);
}
void Baseball::nextBatter(){
 ++order[batting()];balls=strikes=0;
 if(outs>=3){
  uint8_t innings=3+2*engine.settings.matchHalfLength;
  if(half/2+1>=innings && ((half&1) || engine.teams[1].score>engine.teams[0].score)){end();return;}
  ++half;outs=bases=0;
 }
 ready();
}
void Baseball::score(){
 if(engine.teams[batting()].score<99)++engine.teams[batting()].score;
 engine.match.regenerateScoreText();Platform.playSound(Sounds::goal);
}
void Baseball::award(uint8_t count){
 if(count==1){engine.teams[batting()].count(1);if(bases==7)score();if(bases&1){if(bases&2)bases|=4;bases|=2;}bases|=1;}
 else{
  engine.teams[batting()].score=startScore;if(!reached){engine.teams[batting()].count(1);reached=1;}
  uint8_t next=0;
  for(uint8_t n=1;n<=3;++n)if(startBases&(1u<<(n-1))){if(n+count>=4)score();else next|=1u<<(n+count-1);}
  if(count>=4)score();else next|=1u<<(count-1);bases=next;
 }
 finish(count==4?PSTR("HOME RUN"):count==2?PSTR("DOUBLE"):PSTR("WALK"));
 if(half/2+1>=3+engine.settings.matchHalfLength*2 && batting()==1 && engine.teams[1].score>engine.teams[0].score)end();
}
// Height of contact decides the trajectory, timing the direction, and a ball
// off the side of the mark is hit more weakly.
void Baseball::contact(uint8_t type,uint16_t in){
 Ball& b=engine.ball;int8_t timing=int16_t(ticks)-pitchLength,side=aim+bend-batX,low=aimY-batY;
 uint8_t off=mabs(side),height=mabs(low),late=mabs(timing);
 phase=Live;ticks=0;kind=type;owner=255;throwBase=0;settle=0;
 startBases=bases;startScore=engine.teams[batting()].score;repeat=reached=0;active=1;forced=1;runner[0]=0;target[0]=1;
 for(uint8_t n=1;n<=3;++n){runner[n]=uint16_t(n)*256;target[n]=n;if(bases&(1u<<(n-1)))active|=1u<<n;if((bases&((1u<<n)-1))==((1u<<n)-1)){forced|=1u<<n;target[n]=n+1;}}
 b.fixedX=128*16;b.fixedY=224*16;b.fixedZ=0;b.x=128;b.y=224;b.z=0;
 int16_t lift,speed,pull;bool tip=false;
 if(type==Bunt){
  speed=30-off;lift=8-low;
  pull=((in&Input_Dpad_Left)?-16:(in&Input_Dpad_Right)?16:0)+side;
 }else if(type==Power){
  speed=100+8*random(5)-5*off-5*late-3*height;lift=56-7*low+random(9);
  pull=timing*32+side*2;tip=height>3;
 }else{
  speed=74+random(17)-2*off-2*late-height;lift=24-5*low+random(9);
  pull=timing*20+side*2;tip=height>5;
 }
 if(lift<4)lift=4;
 b.velocityX=pull;b.velocityY=-speed;b.velocityZ=lift;
 grounded=lift<14;
 // Where a ball in the air comes down, so fielders can run to meet it.
 uint8_t air=uint8_t(lift)*2/5;landing().x=128+pull*air/16;landing().y=224-speed*air/16;
 if(tip || mabs(pull)>speed){if(type==Bunt && strikes==2){++outs;engine.teams[batting()].count(3);finish(PSTR("STRIKEOUT"));}else{if(strikes<2)++strikes;repeat=1;finish(PSTR("FOUL"));}return;}
 engine.teams[batting()].count(0);message=type==Bunt?PSTR("BUNT"):grounded?PSTR("GROUNDER"):lift<40?PSTR("LINE DRIVE"):PSTR("FLY BALL");messageTicks=20;Platform.playSound(Sounds::largeKick);
}
void Baseball::out(uint8_t n,bool force){
 if(!(active&(1u<<n)))return;
 active&=~(1u<<n);++outs;message=PSTR("OUT");messageTicks=30;Platform.playSound(Sounds::whistle);
 if(force){
  // Runners ahead are no longer forced. Those still on the way go back,
  // unless a trailing runner now has their base; arrivals stay put.
  for(uint8_t r=n+1;r<4;++r)if((active&forced&(1u<<r)) && !claimed(r,r))target[r]=r;
  forced&=(1u<<n)-1;
 }
 if(outs>=3){if(force || (n==0 && runner[0]<256))engine.teams[batting()].score=startScore;bases=0;engine.match.regenerateScoreText();finish(PSTR("THREE OUTS"));}
}
uint8_t Baseball::random(uint8_t limit){
 rng=rng*25173u+13849u;
 return uint16_t((rng>>8)*limit)>>8;
}
// Choose the computer's target, pitch and wind-up. HARD works the edges and
// throws near full effort; NORMAL is mostly over the plate with uneven effort.
// A target past 8 on either axis misses the zone and tempts the batter.
uint16_t Baseball::planPitch(){
 bool hard=engine.settings.difficulty;
 uint8_t chance=random(100);
 aim=hard?4+random(5):random(7);aimY=hard?random(9):random(7);
 if(chance<(hard?20:16))aim=10+random(4);
 else if(chance<(hard?40:32))aimY=10+random(4);
 uint8_t sides=random(4);if(sides&1)aim=-aim;if(sides&2)aimY=-aimY;
 cpuWind=hard?16+random(8):8+random(15);
 uint8_t type=random(3);
 return type==2?Input_Btn_Y:type==1?Input_Btn_X:Input_Btn_B;
}
// Decide once per pitch whether the computer swings, when, and where.
void Baseball::planSwing(){
 bool hard=engine.settings.difficulty;
 uint8_t corner=max(mabs(aim),mabs(aimY));
 cpuSwing=0;
 // Off-speed pitches and the edges spread both the timing and the placement.
 uint8_t place=(hard?6:9)+pitchKind+corner/4,spread=(hard?4:6)+pitchKind;
 cpuX=aim+int8_t(random(place))-int8_t(random(place));cpuY=aimY+int8_t(random(place))-int8_t(random(place));
 // Takes a few strikes, and chases some pitches that miss the zone.
 if(random(100)<(corner>8?(hard?85:75):(hard?10:15)))return;
 if((bases&1) && !outs && !strikes && random(100)<12){swing=Bunt;return;}
 int8_t error=int8_t(random(spread))-int8_t(random(spread));
 if(pitchKind==2)error-=random(3); // Fooled into swinging early.
 cpuSwing=pitchLength-3+error;
}
void Baseball::throwTo(uint8_t base){
 if(owner==255)return;
 Ball& b=engine.ball;b.fixedX=b.x*16;b.fixedY=b.y*16;b.fixedZ=0;
 int16_t dx=int16_t(pgm_read_byte(bx+base))-b.x,dy=int16_t(pgm_read_byte(by+base))-b.y;
 uint8_t flight=max(1,distance(dx,dy)/8);b.velocityX=dx*16/flight;b.velocityY=dy*16/flight;b.velocityZ=0;throwBase=base;owner=255;
 Platform.playSound(Sounds::kick);
}
// Is another runner standing on, or heading for, this base? Home has no limit.
bool Baseball::claimed(uint8_t base,uint8_t n){
 if(base<4)for(uint8_t r=0;r<4;++r)if(r!=n && (active&(1u<<r)) && target[r]==base)return true;
 return false;
}
void Baseball::runners(uint16_t in){
 // Targets stay distinct, so no two runners can meet on a base. Trailing
 // runners turn back first and lead runners go first, each clearing the way.
 if(in&Input_Btn_B)for(uint8_t n=1;n<4;++n){
  uint8_t base=runner[n]>>8;
  if((active&~forced&(1u<<n)) && (runner[n]&255) && !claimed(base,n))target[n]=base;
 }
 if(in&Input_Btn_A)for(uint8_t n=4;n--;){
  uint8_t base=runner[n]>>8;
  if((active&(1u<<n)) && !(runner[n]&255) && !claimed(base+1,n))target[n]=base+1;
 }
 for(uint8_t n=0;n<4;++n)if(active&(1u<<n)){
  uint16_t goal=uint16_t(target[n])*256;
  uint16_t old=runner[n];
  if(runner[n]<goal)runner[n]=min(goal,runner[n]+6);
  else if(runner[n]>goal)runner[n]=max(goal,runner[n]-6);
  if((forced&(1u<<n)) && runner[n]>=uint16_t(n+1)*256)forced&=~(1u<<n);
  if(n==0 && old<256 && runner[n]>=256 && !reached){engine.teams[batting()].count(1);reached=1;}
  if(runner[n]>=1024){score();active&=~(1u<<n);}
 }
}
void Baseball::fielders(){
 Ball& b=engine.ball;uint8_t defense=batting()^1;
 // On NORMAL the computer's fielders react, run and throw more slowly.
 bool slow=!engine.settings.difficulty && seat(defense,0)==255;
 uint8_t closest=0;int16_t best=32767,meetX=b.x,meetY=b.y;
 if(!grounded){meetX=landing().x;meetY=landing().y;}
 for(uint8_t n=0;n<9;++n){Person& p=engine.people[n];int16_t d=distance(p.x-meetX,p.y-meetY);if(d<best){best=d;closest=n;}}
 for(uint8_t role=0;role<2;++role){
  uint16_t in=input(defense,role),down=input(defense,role,true);
  if(down&Input_Btn_R){if(closest!=selected[role^1] || seat(defense,role^1)==255)selected[role]=closest;}
  Person& p=engine.people[selected[role]];
  if(in&15){p.x=max(12,min(244,p.x+((in&2)?2:0)-((in&8)?2:0)));p.y=max(24,min(242,p.y+((in&4)?2:0)-((in&1)?2:0)));}
 }
 for(uint8_t n=0;n<9;++n){
  Person& p=engine.people[n];bool manual=false;
  for(uint8_t r=0;r<2;++r)if(selected[r]==n && (input(defense,r)&15))manual=true;
  bool controlled=(selected[0]==n && seat(defense,0)!=255)||(selected[1]==n && seat(defense,1)!=255);
  if(!manual && (!controlled || (engine.settings.flags&Engine::AimAssist)) && ticks>(slow?16:8) && !(slow && !(ticks&3))){
   int16_t x=pgm_read_byte(fx+n),y=pgm_read_byte(fy+n);
   if(n==closest && owner==255){x=meetX;y=meetY;}
   if(throwBase && n==uint8_t(throwBase==1?4:throwBase==2?2:throwBase==3?3:8)){x=pgm_read_byte(bx+throwBase);y=pgm_read_byte(by+throwBase);}
   p.x+=p.x<x?2:p.x>x?-2:0;p.y+=p.y<y?2:p.y>y?-2:0;
  }
  p.displayFrame=(engine.frameCount&4)?1:0;
 }
 if(owner==255 && !throwBase && b.z<=5){
  closest=0;best=32767;for(uint8_t n=0;n<9;++n){Person& p=engine.people[n];int16_t d=distance(p.x-b.x,p.y-b.y);if(d<best){best=d;closest=n;}}
  if(best<7){
   owner=closest;selected[seat(defense,1)!=255 && closest==selected[1]?1:0]=closest;Platform.playSound(Sounds::bounce);
   if(!grounded && b.velocityZ<0){
    out(0,true);if(phase!=Live)return;
    engine.teams[batting()].score=startScore;engine.match.regenerateScoreText();active=0;forced=0;
    for(uint8_t n=1;n<=3;++n)if(startBases&(1u<<(n-1))){active|=1u<<n;runner[n]=uint16_t(n)*256;target[n]=n;}
   }
   grounded=1;
  }
 }
 if(owner!=255){
  b.x=engine.people[owner].x;b.y=engine.people[owner].y;b.z=0;
  for(uint8_t n=0;n<4;++n)if((active&(1u<<n)) && (runner[n]&255)){
   int16_t x,y;point(runner[n],x,y);if(distance(x-b.x,y-b.y)<6)out(n,forced&(1u<<n));
  }
  uint8_t role=owner==selected[1] && seat(defense,1)!=255;uint16_t down=input(defense,role,true);
  uint8_t base=down&Input_Btn_A?1:down&Input_Btn_X?2:down&Input_Btn_Y?3:down&Input_Btn_B?4:0;
  if(seat(defense,role)==255 && ticks%(slow?20:12)==0){for(uint8_t n=0;n<4;++n)if((active&(1u<<n)) && (runner[n]&255)){base=(runner[n]>>8)+1;break;}}
  if(base)throwTo(base);
 }
}
// One tick of the pitcher against the batter.
void Baseball::duel(){
 uint8_t defense=batting()^1;bool computer=seat(defense,0)==255;
 uint16_t in=input(defense,0),down=input(defense,0,true);
 if(phase==Ready){
  if(in&Input_Dpad_Left)aim=max(-14,aim-1);
  if(in&Input_Dpad_Right)aim=min(14,aim+1);
  if(in&Input_Dpad_Up)aimY=max(-14,aimY-1);
  if(in&Input_Dpad_Down)aimY=min(14,aimY+1);
  if(!wind){
   if(computer)down=ticks>=45?planPitch():0;
   if(ticks>=30 && (down&(Input_Btn_B|Input_Btn_X|Input_Btn_Y))){pitchKind=down&Input_Btn_Y?2:down&Input_Btn_X?1:0;wind=1;}
  }else{
   ++wind;
   bool held=computer?wind<cpuWind:in&(pitchKind==2?Input_Btn_Y:pitchKind==1?Input_Btn_X:Input_Btn_B);
   if(wind>=30 || (wind>=8 && !held)){pitch(pitchKind);return;}
  }
 }else if(pitchKind==1 && (ticks&1) && ticks<pitchLength*5u/8){
  if(in&Input_Dpad_Left)bend=max(-4,bend-1);
  if(in&Input_Dpad_Right)bend=min(4,bend+1);
 }
 uint8_t role=engine.teams[batting()].cooperative?(order[batting()]&1):0;
 if(seat(batting(),role)!=255)batter(input(batting(),role),input(batting(),role,true));
 else if(phase==Pitch){
  if(ticks==1)planSwing();
  in=0;
  if(batX!=cpuX)in|=batX<cpuX?Input_Dpad_Right:Input_Dpad_Left;
  if(batY!=cpuY)in|=batY<cpuY?Input_Dpad_Down:Input_Dpad_Up;
  batter(in,ticks!=cpuSwing?0:balls>strikes || order[batting()]%3==0?Input_Btn_X:Input_Btn_B);
 }
 if(phase==Pitch && ticks>uint16_t(pitchLength+6)){
  bool strike=(swing && swing!=Checked) || (mabs(aim+bend)<=8 && mabs(aimY)<=8);
  if(strike){if(++strikes>=3){++outs;engine.teams[batting()].count(3);finish(PSTR("STRIKEOUT"));}else{ready();message=PSTR("STRIKE");messageTicks=40;}}
  else if(++balls>=4){engine.teams[batting()].count(2);startBases=bases;award(1);}else{ready();message=PSTR("BALL");messageTicks=40;}
  owner=0;
 }
}
void Baseball::batter(uint16_t in,uint16_t down){
 if(swing==NoSwing || swing==Bunt){
  if(in&Input_Dpad_Left)batX=max(-14,batX-1);
  if(in&Input_Dpad_Right)batX=min(14,batX+1);
  if(in&Input_Dpad_Up)batY=max(-14,batY-1);
  if(in&Input_Dpad_Down)batY=min(14,batY+1);
 }
 if(phase!=Pitch)return;
 if(swing==NoSwing){
  if(down&Input_Btn_Y)swing=Bunt;
  else if(down&(Input_Btn_B|Input_Btn_X)){swing=(down&Input_Btn_X) && (engine.settings.flags&Engine::ChargedShots)?Power:Normal;swingTick=ticks+3;}
 }else if(down&Input_Btn_A){
  if(swing==Bunt)swing=NoSwing;
  else if(ticks<swingTick)swing=Checked;
 }
 if(swing==NoSwing || swing==Checked || ticks!=(swing==Bunt?pitchLength:swingTick))return;
 uint8_t early=mabs(int16_t(ticks)-pitchLength),side=mabs(aim+bend-batX),height=mabs(aimY-batY);
 if(early<=(swing==Power?3:5) && side<=(swing==Power?5:swing==Bunt?9:7) && height<=(swing==Power?4:7))contact(swing,in);
 else Platform.playSound(Sounds::slide);
}
void Baseball::update(){
 ++ticks;if(messageTicks)--messageTicks;
 for(uint8_t i=0;i<engine.sessionPlayers;++i)rng=rng*5+Platform.readInput(i)+1;
 uint8_t batRole=engine.teams[batting()].cooperative?(order[batting()]&1):0;
 if(phase==Ready || phase==Pitch)duel();
 else if(phase==Live){
  if(ticks>=5)closeUp=0;
  Ball& b=engine.ball;
  if(owner==255){
   b.fixedX+=b.velocityX;b.fixedY+=b.velocityY;
   if(!throwBase){b.fixedZ+=b.velocityZ;b.velocityZ-=5;if(b.fixedZ<=0){b.fixedZ=0;b.velocityZ=0;grounded=1;b.velocityX=b.velocityX*15/16;b.velocityY=b.velocityY*15/16;}}
   b.x=b.fixedX/16;b.y=b.fixedY/16;b.z=b.fixedZ/16;
   if(throwBase){
    int16_t x=pgm_read_byte(bx+throwBase),y=pgm_read_byte(by+throwBase);
    if(distance(x-b.x,y-b.y)<10){
     uint8_t base=throwBase;throwBase=0;owner=base==1?4:base==2?2:base==3?3:8;engine.people[owner].x=x;engine.people[owner].y=y;
     for(uint8_t n=0;n<4;++n)if((active&forced&(1u<<n)) && n+1==base && runner[n]<uint16_t(base)*256){out(n,true);break;}
     Platform.playSound(Sounds::bounce);
    }
   }else if(b.y<30 || b.x<16 || b.x>240){award(grounded?2:4);return;}
  }
  if(phase!=Live)return;
  fielders();if(phase!=Live)return;
  uint16_t in=input(batting(),engine.teams[batting()].cooperative?(batRole^1):0);if(seat(batting(),batRole)==255)in=owner==255 && !throwBase?Input_Btn_A:0;
  if(grounded || (in&Input_Btn_A))runners(in);
  else if(active&1){runner[0]=min(uint16_t(256),uint16_t(runner[0]+6));}
  bool moving=false;for(uint8_t n=0;n<4;++n)if((active&(1u<<n)) && (runner[n]&255))moving=true;
  if(owner!=255 && !moving && !(in&Input_Btn_A))++settle;else settle=0;
  if(settle>=30 || ticks>600){
   // After a timeout, award runners in motion the base they were heading for.
   bases=0;for(uint8_t n=0;n<4;++n)if(active&(1u<<n)){if(target[n]>=4)score();else bases|=1u<<(target[n]-1);}
   finish(PSTR("SAFE"));
  }
  if(half/2+1>=3+engine.settings.matchHalfLength*2 && batting()==1 && engine.teams[1].score>engine.teams[0].score){end();return;}
 }else if(phase==Dead && ticks>=60){if(repeat){repeat=0;ready();}else nextBatter();}
 engine.match.regenerateScoreText();
 int16_t cx=engine.ball.x-68,cy=engine.ball.y-engine.ball.z/2-40;
 engine.camera.x=max(0,min(120,cx));engine.camera.y=max(0,min(176,cy));
}
void Baseball::draw(){
 if(closeUp)drawCloseUp();else drawField();
 drawHud();
}
void Baseball::drawField(){
 setGrassScroll(engine.camera.y);
 // The field tile map is baked offline; clipping uses the existing assembler blitter.
 extern const uint8_t* const baseballTiles;extern const uint8_t* const baseballMap;
 for(int y=0;y<11;++y)for(int x=0;x<18;++x){
  int tx=engine.camera.x/8+x,ty=engine.camera.y/8+y;
  if(tx>=32||ty>=32)continue;
  uint8_t tile=pgm_read_byte(baseballMap+ty*32+tx);
  if(tile)drawBitmap(x*8-(engine.camera.x&7),y*8-(engine.camera.y&7),baseballTiles+tile*8,8,8,1);
 }
 for(uint8_t n=0;n<9;++n)engine.renderer.drawPerson(n);
 for(uint8_t n=0;n<4;++n)if((phase==Live && (active&(1u<<n))) || (phase!=Live && n && (bases&(1u<<(n-1))))){
  Person& p=engine.people[10];if(phase==Live)point(runner[n],p.x,p.y);else point(uint16_t(n)*256,p.x,p.y);
  p.team=batting();uint8_t leg=phase==Live?(runner[n]>>8):n;p.displayFrame=((leg==1||leg==2)?6:3)+((engine.frameCount&4)?1:0);engine.renderer.drawPerson(10);
 }
 int x=engine.ball.x-engine.camera.x,y=engine.ball.y-engine.camera.y;
 fillRect(x-2,y,5,2,0);fillRect(x-2,y-engine.ball.z-2,5,5,0);fillRect(x-1,y-engine.ball.z-1,3,3,1);
 for(uint8_t role=0;role<2;++role){
  Person& p=engine.people[selected[role]];char label[2]={(char)('1'+seat(batting()^1,role)),0};
  if(seat(batting()^1,role)!=255)engine.renderer.drawText(smallFont,label,p.x-engine.camera.x-2,p.y-engine.camera.y-23,1,true);
 }
 if(messageTicks && message){uint8_t len=strlen_P(message);fillRect(0,68,136,12,0);engine.renderer.drawText(smallFont,message,(136-len*6)/2,70,1);}
 else if(phase==Live){
  bool localBat=engine.seatTeam(Platform.localSeat)==batting();
  fillRect(0,70,136,10,0);engine.renderer.drawText(smallFont,localBat?PSTR("RUN A:GO B:BACK"):PSTR("A1 X2 Y3 B:HOME"),8,72,1);
 }

 // Independent field overview; the kernel alternates transparency at 60Hz.
 memset(radarPixels,0,186);
 for(uint8_t n=0;n<9;++n){Person& p=engine.people[n];uint8_t x=p.x/12,y=p.y/9,at=y*6+(x/8)*2,bit=128u>>(x&7);if(p.team)radarPixels[at]|=bit;radarPixels[at+1]|=bit;}
 uint8_t rx=max(0,min(23,engine.ball.x/12)),ry=max(0,min(29,engine.ball.y/9));radarPixels[ry*6+(rx/8)*2+1]|=128u>>(rx&7);
 radarMode=Platform.radarBlend?2:1;
}
void Baseball::drawHud(){
 drawHudText(engine.match.scoreText,0);
 hudTiles[6]=half&1?14:32;hudTiles[7]=3+half/2+1;
 hudTiles[8]=14;hudTiles[9]=3+balls;hudTiles[11]=31;hudTiles[12]=3+strikes;hudTiles[14]=27;hudTiles[15]=3+outs;
 // The pitch stays secret until it has been played.
 if(phase!=Pitch && !wind)hudTiles[17]=pitchKind==1?15:pitchKind==2?31:18;
 uint8_t shown=bases;if(phase==Live){shown=0;for(uint8_t n=0;n<4;++n)if((active&(1u<<n)) && !(runner[n]&255) && runner[n]>=256 && runner[n]<1024)shown|=1u<<((runner[n]>>8)-1);}
 for(uint8_t n=0;n<3;++n)hudTiles[21+n]=(shown&(1u<<n))?4+n:39;
 if(Platform.mode==UzeboxPlatform::OnlineFour || Platform.mode==UzeboxPlatform::LinkHost || Platform.mode==UzeboxPlatform::LinkJoin){char p[3]={'P',(char)('1'+Platform.localSeat),0};drawHudText(p,25);}
}
