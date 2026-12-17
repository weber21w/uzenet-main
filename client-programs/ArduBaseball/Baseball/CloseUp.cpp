// The pitcher against the batter, seen from behind the plate. Drawing only:
// nothing here may change a rule, because consoles draw different hints.
#include "../Soccer/Engine.h"
#include "Baseball.h"
#include "../Uzebox/Generated/BattingAssets.inc.h"
#include <string.h>
enum { PlateX=76,ZoneY=47,ReleaseX=68,ReleaseY=18 };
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
static void figure(const uint8_t* sprite,const uint8_t* crop,uint8_t pose,int16_t x,uint8_t y,uint8_t team){
 crop+=pose*6;const uint8_t* data=sprite+pgm_read_word(crop);
 x+=pgm_read_byte(crop+2);y+=pgm_read_byte(crop+3);
 uint8_t w=pgm_read_byte(crop+4),h=pgm_read_byte(crop+5);uint16_t size=(w+7)/8*h;
 drawColourMask(x,y,data,w,h,0);drawColourMask(x,y,data+size,w,h,2);drawColourMask(x,y,data+size*2,w,h,team?3:2);
}
static void ball(int16_t x,int16_t y,uint8_t size){
 const uint8_t* data=closeBall+size*48;
 drawColourMask(x-6,y-6,data,16,12,0);drawColourMask(x-6,y-6,data+24,16,12,2);
}
static void reticle(int16_t x,int16_t y,uint8_t colour){
 fillColourRect(x-4,y,3,1,colour);fillColourRect(x+2,y,3,1,colour);
 fillColourRect(x,y-4,1,3,colour);fillColourRect(x,y+2,1,3,colour);
}
void Baseball::drawCloseUp(){
 uint8_t defense=batting()^1,pitching=seat(defense,0),hitter=seat(batting(),engine.teams[batting()].cooperative?(order[batting()]&1):0);
 bool flying=phase==Pitch,contact=phase==Live;
 backdrop();
 figure(pitcherSprite,pitcherCrop,flying?(ticks<14?2:0):phase==Ready && wind?1:0,64,12,defense);
 for(uint8_t side=0;side<2;++side){fillRect(PlateX-12,ZoneY-12+side*24,25,1,1);fillRect(PlateX-12+side*24,ZoneY-12,1,25,1);}
 uint8_t pose=0;
 if(swing==Bunt)pose=phase==Dead?0:3;
 else if(swing==Normal || swing==Power){
  if(flying)pose=uint16_t(ticks+1)<swingTick?0:ticks<uint16_t(swingTick+3)?1:2;else pose=contact && ticks<2?1:2;
 }
 figure(batterSprite,batterCrop,pose,14+batX/2,22,batting());
 int8_t endX=pixels(aim+bend),endY=pixels(aimY);
 if(phase==Ready || flying){
  // Only the pitcher's own screen may show the target.
  bool mine=Platform.mode==UzeboxPlatform::Solo?pitching==0:Platform.mode!=UzeboxPlatform::LocalTwo && pitching==Platform.localSeat;
  if(mine){reticle(PlateX+endX,ZoneY+endY+1,0);reticle(PlateX+endX,ZoneY+endY,3);}
  else if(flying && hitter==0 && Platform.mode==UzeboxPlatform::Solo && !engine.settings.difficulty && ticks>pitchLength/2)reticle(PlateX+endX,ZoneY+endY,0);
  int16_t x=PlateX+pixels(batX)-8,y=ZoneY+pixels(batY)-5;
  drawColourMask(x,y,batMark,16,10,0);drawColourMask(x,y,batMark+20,16,10,2);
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
 if(wind && phase==Ready){ // The marked band is full speed; above it is wild.
  fillRect(118,20,8,32,0);fillRect(120,22+28-wind+1,4,wind-1,1);
  fillColourRect(118,22+28-22,8,1,3);fillColourRect(118,22+28-17,8,1,3);
 }
 radarMode=0;
 if(messageTicks && message){uint8_t len=strlen_P(message);fillRect(0,0,136,9,0);engine.renderer.drawText(smallFont,message,(136-len*6)/2,1,1);}
 else if(phase==Ready && !wind){
  char label[]="BAT:1 PIT:2";
  label[4]=hitter==255?'C':'1'+hitter;label[10]=pitching==255?'C':'1'+pitching;
  fillRect(0,0,136,9,0);engine.renderer.drawText(smallFont,label,35,1,1,true);
 }
}
