#include <avr/pgmspace.h>
#include <stddef.h>
#include "spi_video/mole_video.h"
#include "vs_view.h"
#include "net/mole_network.h"
#include "data/vs_graphics.inc"
static uint8_t scene,paint,last_phase;
static void glyph(uint8_t x,uint8_t y,char ch){
 if(!(paint&2))return;
 uint8_t i;
 if(ch>='A' && ch<='Z')i=ch-'A'+1;
 else if(ch>='0' && ch<='9')i=ch-'0'+27;
 else switch(ch){case ' ':i=0;break;case ':':i=37;break;case '-':i=38;break;
  case '/':i=39;break;case '!':i=40;break;case '>':i=41;break;default:return;}
 uint8_t row=scene==MOLE_VS_UI_SCENE?32:scene-MOLE_VS_SCENE_FIRST;
 MoleVideoSetTile(x,y,pgm_read_byte(vs_fonts+row*2+(i!=0))+i);
}
static void text(uint8_t x,uint8_t y,const char *p){char c;while((c=pgm_read_byte(p++)) && x<20)glyph(x++,y,c);}
static void number(uint8_t x,uint8_t y,uint8_t n){glyph(x,y,'0'+n/10);glyph(x+1,y,'0'+n%10);}
static void load(uint8_t id){paint=3;scene=id;MoleVideoScene(id);for(uint8_t i=0;i<32;i++)mole_sprites[i].x=160;MoleVideoSprites(1);}
/* Keep temporary terrain arrays off draw's stack during nested SD/SPI calls
 * and audio interrupts. LTO otherwise inlines these single-use helpers. */
static __attribute__((noinline)) void field(const MoleVs *v,uint8_t layer){
 const uint8_t *stamps=vs_stamps+(uint16_t)(scene-MOLE_VS_SCENE_FIRST)*MOLE_VS_STAMP_BYTES;
 uint8_t original=pgm_read_byte(vs_arena_boots+v->stage*2+layer);
 for(uint8_t row=0;row<7;++row){
  uint8_t kinds[9],base=row*9;
  for(uint8_t x=0;x<9;++x)kinds[x]=255;
  if(!layer)for(uint8_t i=0;i<8;++i){
   const VsCabbage *c=&v->cabbage[i];
   if(c->home>=base && c->home<base+9 &&
      (c->state!=VS_GROUND || c->x/16!=c->home-base || c->y/16!=row))kinds[c->home-base]=0;
  }
  for(uint8_t x=0;x<9;++x){
   uint8_t c=base+x,f=MoleVsFlags(v,c);
   if(MoleVsHole(v,c)){if(!(f&4))kinds[x]=1;}
   else if(f&4)kinds[x]=layer?3:0;
   else if(MoleVsTunnel(v,c) && !(f&8) && !(f&(layer?2:1)))kinds[x]=layer?3:4;
  }
  if(original>=base && original<base+9 && v->boots[layer]!=original)
   kinds[original-base]=MoleVsHole(v,original)?1:layer?3:0;
  uint8_t boot=v->boots[layer];if(boot>=base && boot<base+9)kinds[boot-base]=5;
  if(!layer)for(uint8_t i=0;i<8;++i){
   const VsCabbage *c=&v->cabbage[i];
   if(c->y/16==row && c->x<144){
    if(c->state==VS_GROUND)kinds[c->x/16]=2;
    else if(c->state==VS_AWAY && c->dir)kinds[c->x/16]=c->dir==1?7:8;
   }
  }
  MoleVideoFieldRow(3+row*2,kinds,stamps);
 }
}
static uint8_t pose(uint8_t slot,uint8_t id,int16_t x,int16_t y,uint8_t flip){
 uint16_t off;MoleVideoDataRead(vs_pose_offsets+id*2,&off,2);
 uint8_t n=MoleVideoData(vs_pose_data+off++);
 while(n-- && slot<32){
  uint8_t piece[4];MoleVideoDataRead(vs_pose_data+off,piece,4);off+=4;
  int8_t dx=piece[0],dy=piece[1];uint8_t tile=piece[2],flags=piece[3];
  mole_sprites[slot++]=(struct MoleSprite){x+(flip?8-dx:dx),y+dy,tile,flags^flip};
 }
 return slot;
}
static __attribute__((noinline)) uint8_t cabbage_changed(const MoleVs *v,uint8_t id){
 uint8_t background[24];
 for(uint8_t i=0;i<8;++i){
  const VsCabbage *c=&v->cabbage[i];
  uint8_t kind=c->state==VS_GROUND?2:c->state==VS_AWAY && c->dir?(c->dir==1?7:8):0;
  background[i*3]=kind;
  background[i*3+1]=kind?(c->y/16)*9+c->x/16:255;
  background[i*3+2]=c->home;
 }
 /* Rolling/airborne/held cabbages are sprites, not background mutations. */
 return MoleVideoChanged(id,16,background,sizeof(background));
}
void MoleVsLobby(uint8_t phase){
 load(MOLE_VS_UI_SCENE);text(3,2,PSTR("MOLE MANIA VS"));text(6,4,PSTR("UZENET"));
 if(phase==MOLE_NET_ENTER)text(1,8,PSTR("CONNECTING MODULE"));
 else if(phase==MOLE_NET_MATCH)text(1,8,PSTR("WAITING FOR PLAYER"));
 else if(phase==MOLE_NET_ERROR){text(3,8,PSTR("LINK INTERRUPTED"));text(1,10,PSTR("CHECK UZENET MODULE"));text(6,12,PSTR("ERR "));number(10,12,MoleNetError());}
 else if(phase==MOLE_NET_ENDING)text(4,8,PSTR("ENDING MATCH"));
 else text(2,8,PSTR("CONNECTING PLAYER"));
 text(4,15,PSTR("B TO RETURN"));
}
static void draw(const MoleVs *v,uint8_t seat,const VsActor *local,uint8_t clock){
 uint8_t entering=last_phase!=v->phase;last_phase=v->phase;
 /* Bit 1 identifies the shared bonus view; bit 0 remains the player seat. */
 uint8_t view=seat;seat&=1;
 const VsActor *muddy=local && seat==v->round?local:&v->muddy;
 const VsActor *jinbe=local && seat!=v->round?local:&v->jinbe;
 uint8_t layer=v->under && seat==v->round;
 if(v->phase==VS_STAGE || v->phase==VS_READY || v->phase==VS_PLAY){
  if(v->phase==VS_STAGE)layer=0;
  uint8_t id=MOLE_VS_SCENE_FIRST+v->stage*2+layer,changed=3;
  if(v->phase==VS_PLAY){
   changed=MoleVideoChanged(id,0,v->holes,16);
   if(!layer)changed|=cabbage_changed(v,id);
   changed|=MoleVideoChanged(id,80,v->boots,2);
   changed|=entering;
   uint8_t hud=MoleVideoChanged(id,64,&v->phase,offsetof(MoleVs,subsecond)-offsetof(MoleVs,phase));
   hud|=MoleVideoChanged(id,82,&v->seconds,2);
   uint8_t hint=v->hoe_state==VS_HOE_DROPPED && !layer && seat!=v->round;
   hud|=MoleVideoChanged(id,84,&hint,1);
   hud|=MoleVideoChanged(id,85,&view,1);
   changed=changed?3:hud?2:0;
   MoleVideoPreserveScene();
  }
  load(id);paint=changed;
  if(changed)MoleVideoRestoreRow(17);
  if(v->phase==VS_STAGE){text(0,0,PSTR("STAGE"));number(6,0,v->stage+1);text(9,0,PSTR("P1 SELECTS"));text(0,17,PSTR("ARROWS  A TO CONFIRM"));text(0,1,PSTR("WINS P1"));number(8,1,v->wins[0]);text(11,1,PSTR("P2"));number(14,1,v->wins[1]);return;}
  if(paint&1)field(v,layer);
  uint8_t slot=0;
  for(uint8_t i=0;i<8;i++){
   const VsCabbage *c=&v->cabbage[i];
   if(c->state==VS_HELD && !layer)slot=pose(slot,19,8+c->x,16+c->y,0);
   else if((c->state==VS_ROLL || c->state==VS_AIR) && !layer)slot=pose(slot,19,8+c->x,24+c->y-(c->state==VS_AIR?8:0),0);
  }
  /* Keep Jinbe's slots stable when Muddy blinks or goes underground. */
  uint8_t muddy_slot=slot;
  uint8_t muddy_cell=((muddy->y+8)/16)*9+(muddy->x+8)/16;
  if(!v->under || seat==v->round || MoleVsHole(v,muddy_cell)){
   if(!v->hurt || !(v->frame&4)){
    uint8_t walk=((muddy->x|muddy->y)&15)?(((local && seat==v->round?clock:v->round_ticks)>>2)&3):0;
    uint8_t id=v->under?muddy->dir*2+(walk&1):VS_MUDDY_WALK_POSE+muddy->dir*4+walk;
    slot=pose(slot,id,8+muddy->x,(v->under?32:24)+muddy->y,0);
   }
  }
  slot=muddy_slot+4;
  if(!layer){
   uint8_t walk=((jinbe->x|jinbe->y)&15)?(((local && seat!=v->round?clock:v->round_ticks)>>2)&3):0;
   uint8_t id=VS_JINBE_WALK_POSE+jinbe->dir*4+walk;
   if(v->hoe_state==VS_HOE_SWING)id=VS_JINBE_SWING_POSE+jinbe->dir*4+(jinbe->cooldown>36?0:jinbe->cooldown>20?1:jinbe->cooldown>8?2:3);
   else if(v->hoe_state==VS_HOE_WINDUP)id=VS_JINBE_THROW_POSE+jinbe->dir*2+(v->hoe_tick<6);
   else if(v->hoe_state!=VS_HOE_HELD)id=VS_JINBE_UNARMED_POSE+jinbe->dir;
   if(!jinbe->stun || !(v->frame&4))slot=pose(slot,id,8+jinbe->x,16+jinbe->y,0);
  }
  if(!layer && v->hoe_state>=VS_HOE_FLYING){
   uint8_t id=v->hoe_state==VS_HOE_DROPPED?24:20+((v->round_ticks>>2)&3);
   int16_t y=24+v->hoe_y;
   if(v->hoe_state==VS_HOE_BOUNCE)y-=v->hoe_tick<8?v->hoe_tick:16-v->hoe_tick;
   if(v->hoe_state==VS_HOE_DROPPED)y+=8;
   slot=pose(slot,id,8+v->hoe_x,y,0);
  }
  if(!layer && v->hoe_state==VS_HOE_DROPPED && seat!=v->round)text(5,17,PSTR("FIND HOE"));
  if(!layer && v->maggie_tick){
   uint16_t age=415-v->maggie_tick;
   if(age<325){
    uint8_t flip=((v->round_ticks-900)/925)&1;
    int16_t x=age<96?168-age:age<229?72:72-(age-229);
    if(flip)x=144-x;
    uint8_t id=age<96?0:age<192?1+((age>>4)&1):age<229?3:4;
    slot=pose(slot,VS_MAGGIE_POSE+id,x,128,flip);
   }
  }
  text(0,0,seat==v->round?PSTR("MUDDY"):PSTR("JINBE"));
  text(7,0,PSTR("C"));number(8,0,v->score[v->round]);text(13,0,PSTR("TIME"));number(18,0,v->seconds);
  if(v->held!=255 && v->charge>=96 && seat==v->round)text(3,17,PSTR("THROW READY"));
  if(v->phase==VS_READY){text(1,16,PSTR("ROUND"));number(7,16,v->round+1);text(10,16,PSTR("A READY"));}
  return;
 }
 load(MOLE_VS_UI_SCENE);
 if(v->phase==VS_SKILL){
  text(3,2,PSTR("SELECT SKILL"));text(2,4,PSTR("LOW          HIGH"));
  for(uint8_t i=0;i<2;i++){
   text(2,7+i*3,i?PSTR("P2"):PSTR("P1"));
   for(uint8_t j=0;j<7;j++)glyph(6+j,7+i*3,j==v->skill[i]?'>':'-');
   if(v->confirmed&(1<<i))text(16,7+i*3,PSTR("OK"));
  }
  text(1,14,PSTR("LEFT RIGHT  A READY"));
 }else{
  text(2,2,v->phase==VS_TURN?PSTR("CHANGE ROLES"):PSTR("MATCH RESULT"));
  text(2,4,PSTR("WINS P1"));number(10,4,v->wins[0]);text(13,4,PSTR("P2"));number(16,4,v->wins[1]);
  text(2,6,PSTR("P1 CABBAGES"));number(15,6,v->score[0]);text(2,8,PSTR("P2 CABBAGES"));number(15,8,v->score[1]);
  text(2,10,PSTR("TIME P1"));number(10,10,v->left[0]);text(2,11,PSTR("TIME P2"));number(10,11,v->left[1]);
  if(v->phase==VS_RESULT){int8_t w=MoleVsWinner(v);text(4,13,w<0?PSTR("DRAW"):w?PSTR("P2 WINS"):PSTR("P1 WINS"));}
  text(1,15,PSTR("BOTH PRESS A"));
 }
 text(0,17,PSTR("START SELECT TO EXIT"));
}

void MoleVsDraw(const MoleVs *v,uint8_t seat){draw(v,seat,0,0);}
void MoleVsDrawPredicted(const MoleVs *v,uint8_t seat,uint16_t pad,uint8_t confirmed){
 static uint8_t age=8,clock;
 if(confirmed)age=0;else if(age<8)++age;
 ++clock;
 uint8_t muddy=seat==v->round,n=MoleNetPreviewCount();
 const VsActor *actor=muddy?&v->muddy:&v->jinbe;
 if(v->phase!=VS_PLAY){age=8;MoleVsDraw(v,seat);return;}
 uint16_t controls=pad;
 for(uint8_t i=0;i<n && i<4;++i)controls|=MoleNetPreviewInput(i);
 if(MoleNetPhase()!=MOLE_NET_PLAY || age>=8 || n>4 || (controls&269u) ||
    actor->stun || actor->cooldown || (muddy && (v->held!=255 || v->hurt))){MoleVsDraw(v,seat);return;}
 VsActor preview=*actor;
 if(n>2)n=2;
 for(uint8_t i=0;i<n;++i)MoleVsPreviewStep(v,&preview,muddy,MoleNetPreviewInput(i));
 MoleVsPreviewStep(v,&preview,muddy,pad);
 draw(v,seat,&preview,clock);
}
void MoleVsDrawBonus(const MoleVs *v){
 if(v->phase==VS_PLAY){MoleVsDraw(v,2);text(0,0,PSTR("BONUS"));return;}
 load(MOLE_VS_UI_SCENE);
 text(4,4,v->score[0]==8?PSTR("BONUS CLEAR"):PSTR("TRY AGAIN"));
 text(2,7,PSTR("CABBAGES"));number(13,7,v->score[0]);
 if(v->score[0]==8)text(5,10,PSTR("20 POINTS"));
 text(3,14,PSTR("A TO RETURN"));
}
