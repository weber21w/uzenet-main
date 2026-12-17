// The pitcher against the batter, seen from behind the plate. Drawing only:
// nothing here may change a rule, because consoles draw different hints.
#include "../Soccer/Engine.h"
#include "Baseball.h"
#include "../Uzebox/Generated/BattingAssets.inc.h"
#include <string.h>
enum { PlateX=76,ZoneY=47,ReleaseX=68,ReleaseY=18,LeadX=83,LeftLeadX=27,LeadY=1 };
static int8_t pixels(int8_t units){return units*3/2;}
static void backdrop(){
 for(uint8_t y=0;y<DISPLAYHEIGHT;++y)
  colourGrass[y]=y<9?0x49:y<14?0x50:(y>=26 && y<31) || y>=50?0x14:(y/5)&1?0x18:0x20;
 // Unpack into the planes: ink clears the low one, white sets the high one.
 const uint8_t* ink=closeInk;const uint8_t* white=closeWhite;
 uint8_t inkRun=0,whiteRun=0;uint8_t* low=sBuffer;
 for(uint16_t n=COLOUR_PLANE_SIZE;n--;++low){
  if(inkRun)--inkRun;
  else{uint8_t bits=pgm_read_byte(ink++);if(bits)*low=~bits;else inkRun=pgm_read_byte(ink++)-1;}
  if(whiteRun)--whiteRun;
  else{uint8_t bits=pgm_read_byte(white++);if(bits)low[COLOUR_PLANE_SIZE]=bits;else whiteRun=pgm_read_byte(white++)-1;}
 }
}
enum { BatterArt=0,PitcherArt=4,BallArt=7,MarkArt=12 };
static void figure(uint8_t art,int16_t x,int16_t y,uint8_t team=0,uint8_t cap=0,bool mirror=false){
 drawFigure(x,y,closeArt+pgm_read_word(closeArtAt+art*2),team,cap,mirror);
}
static void ball(int16_t x,int16_t y,uint8_t size){figure(BallArt+size,x-6,y-6);}
static void reticle(int16_t x,int16_t y,uint8_t colour){
 fillColourRect(x-4,y,3,1,colour);fillColourRect(x+2,y,3,1,colour);
 fillColourRect(x,y-4,1,3,colour);fillColourRect(x,y+2,1,3,colour);
}
void Baseball::drawCloseUp(){
 uint8_t defense=batting()^1,pitching=seat(defense,0),hitter=seat(batting(),engine.teams[batting()].cooperative?(order[batting()]&1):0);
 bool flying=phase==Pitch,contact=phase==Live;
 backdrop();
 figure(PitcherArt+(flying?(ticks<14?2:0):phase==Ready && wind?1:0),64,12,defense,5);
 for(uint8_t side=0;side<2;++side){fillRect(PlateX-12,ZoneY-12+side*24,25,1,1);fillRect(PlateX-12+side*24,ZoneY-12,1,25,1);}
 uint8_t pose=0;
 if(swing==Bunt)pose=phase==Dead?0:3;
 else if(swing==Normal || swing==Power){
  if(flying)pose=uint16_t(ticks+1)<swingTick?0:ticks<uint16_t(swingTick+3)?1:2;else pose=contact && ticks<2?1:2;
 }
 // Left-handed batters stand on the other side; the meter and diamond swap too.
 bool left=lefty();uint8_t meter=left?10:118,lead=left?LeftLeadX:LeadX;
 figure(BatterArt+pose,(left?2*PlateX-14:14)+batX/2,22,batting(),15,left);
 int8_t endX=pixels(aim+bend),endY=pixels(aimY);
 if(phase==Ready || flying){
  // Only the pitcher's own screen may show the target.
  bool mine=Platform.mode==UzeboxPlatform::Solo?pitching==0:Platform.mode!=UzeboxPlatform::LocalTwo && pitching==Platform.localSeat;
  if(mine){reticle(PlateX+endX,ZoneY+endY+1,0);reticle(PlateX+endX,ZoneY+endY,3);}
  else if(flying && hitter==0 && Platform.mode==UzeboxPlatform::Solo && !engine.settings.difficulty && ticks>pitchLength/2)reticle(PlateX+endX,ZoneY+endY,0);
  figure(MarkArt,PlateX+pixels(batX)-8,ZoneY+pixels(batY)-5);
 }
 if(flying){
  // Perspective: the plate is two and a half times nearer than the mound.
  uint16_t part=ticks>=pitchLength?256:ticks*256u/pitchLength;
  uint16_t near=uint32_t(part)*256/(part+(256-part)*5/2);
  // Bends away from the straight line, and back onto it at the plate.
  int16_t arc=(near*(256-near))>>8;
  int16_t x=ReleaseX+(((PlateX-ReleaseX+endX)*int32_t(near))>>8),y=ReleaseY+(((ZoneY-ReleaseY+endY)*int32_t(near))>>8);
  if(pitchKind){y-=arc>>(pitchKind==1?3:4);if(pitchKind==1)x-=arc>>3;}
  fillRect(x-2-(near>>7),34+(near>>3)+(near>>6),4+(near>>6),1,0);
  if(ticks<uint16_t(pitchLength+3))ball(x,y,near>200?4:near>130?3:near>80?2:near>45?1:0);
 }else if(contact)ball(PlateX+endX+engine.ball.velocityX*int16_t(ticks)/8,ZoneY+endY-int16_t(ticks)*(4+engine.ball.velocityZ/8),ticks<2?3:ticks<4?2:1);
 if(wind && phase==Ready){ // The marked band is full speed; above it is wild. It narrows with fatigue.
  fillRect(meter,20,8,32,0);fillRect(meter+2,22+28-wind+1,4,wind-1,1);
  fillColourRect(meter,22+28-22+fatigue(defense),8,1,3);fillColourRect(meter,22+28-17,8,1,3);
 }
 if(bases){ // Who is on base, and how far a stealing runner has got.
  for(uint8_t n=0;n<4;++n){int16_t x,y;point(uint16_t(n)*256,x,y);fillRect(lead+x/6,LeadY+y/10,2,2,0);}
  for(uint8_t n=1;n<4;++n)if(bases&(1u<<(n-1))){
   int16_t x,y;point(runner[n],x,y);x=lead+x/6;y=LeadY+y/10;
   fillRect(x-1,y-1,4,4,0);fillColourRect(x,y,2,2,batting()?3:2);
  }
 }
 radarMode=0;
 if(messageTicks && message){uint8_t len=strlen_P(message);fillRect(0,0,136,9,0);engine.renderer.drawText(smallFont,message,(136-len*6)/2,1,1);}
 else if(phase==Ready && !wind){
  char label[]="BAT:1 PIT:2";
  label[4]=hitter==255?'C':'1'+hitter;label[10]=pitching==255?'C':'1'+pitching;
  fillRect(0,0,136,9,0);
  if(pitching!=255 && fatigue(defense)>1 && rested(defense))engine.renderer.drawText(smallFont,PSTR("R:RELIEVER"),35,1,1);
  else engine.renderer.drawText(smallFont,label,35,1,1,true);
  // The pitcher's strength, in quarters.
  for(uint8_t n=0;n<4;++n)fillColourRect(105+n*5,3,4,4,n<4-fatigue(defense)?1:3);
 }
}
