#!/usr/bin/env python3
"""Run the actual game/compositor C against checked SPI and FAT host stubs.

The independent oracle uses original RGB332 tiles and sprite art, not the new
packed asset palettes. The linked-AVR test separately verifies assembly spans.
"""
from pathlib import Path
import argparse
import ast
import json
import os
import shutil
import subprocess

from build_spi_assets import collect, ROOT

OUT=ROOT/'build/spi-tests'


def main(cc=None,output=None,game_source=None,generate_only=False):
    global OUT
    if output:OUT=Path(output).resolve()
    OUT.mkdir(parents=True,exist_ok=True)
    arrays,scenes=collect()
    vs=json.loads((ROOT/'data/vs_assets.json').read_text())
    quest=arrays['packed_sprite_tiles'];source_sprites=quest+sum(vs['sprites'],[])
    quest_colors={c:4+i for i,c in enumerate(sorted(set(quest)-{0}))}
    vs_colors={c:4+i for i,c in enumerate(vs['object_colors'])}
    oracle=[]
    for i in range(0,len(source_sprites),64):
        colors=quest_colors if i<len(quest) else vs_colors
        oracle.append('{'+','.join(str(colors[c] if c else 0) for c in source_sprites[i:i+64])+'}')
    (OUT/'sprite_oracle.h').write_text('static const uint8_t reference_sprites[][64]={'+','.join(oracle)+'};\n')
    (OUT/'avr').mkdir(exist_ok=True)
    (OUT/'petitfatfs').mkdir(exist_ok=True)
    (OUT/'avr/pgmspace.h').write_text('#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char *)(p))\n#define pgm_read_word(p) (*(const unsigned short *)(p))\n#define PSTR(s) (s)\n')
    original=ast.parse((ROOT/'tools/test_gameplay.py').read_text())
    fn=next(n for n in original.body if isinstance(n,ast.FunctionDef) and n.name=='main')
    header=next(n.value.value for n in fn.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='header' for t in n.targets))
    header=header.replace('#define VIDEO_MODE 14','#define VIDEO_MODE 0').replace('#define SCROLLING 1','#define SCROLLING 0')
    header='#pragma once\ntypedef unsigned char u8;\ntypedef unsigned short u16;\ntypedef unsigned long u32;\n'+header
    header+='\nstatic void ClearVsyncFlag(void) {}\nextern unsigned char vram[360],live_palette[128];\n'
    commands=sorted(set(__import__('re').findall(r'\b(?:PC_\w+|PATCH_END)\b',(ROOT/'data/mole_audio_patches.inc').read_text())))
    header+='\n'.join(f'#define {n} {i}' for i,n in enumerate(commands))+'\n'
    (OUT/'uzebox.h').write_text(header)
    (OUT/'spiram.h').write_text('''#pragma once
#include <stdint.h>
uint8_t SpiRamInitGetSize(void);
void SpiRamReadInto(uint8_t,uint16_t,void*,uint16_t);
void SpiRamWriteFrom(uint8_t,uint16_t,const void*,uint16_t);
uint8_t SpiRamReadU8(uint8_t,uint16_t);
void SpiRamWriteU8(uint8_t,uint16_t,uint8_t);
''')
    (OUT/'petitfatfs/pff.h').write_text('''#pragma once
#include <stdint.h>
typedef unsigned short UINT;
typedef struct {uint32_t fsize;} FATFS;
#define FR_OK 0
int pf_mount(FATFS*);
int pf_open(const char*);
int pf_lseek(uint32_t);
int pf_read(void*,UINT,UINT*);
''')
    code=r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <stdint.h>
#include <petitfatfs/pff.h>
uint8_t vram[360],live_palette[128];
static uint8_t spi_memory[131072];
static FILE *file;
static FATFS *mounted;
static unsigned background_reads,spi_read_bytes,spi_write_bytes;
static unsigned raw=1,corrupt=0,legacy=0,reads=0,snapshots=0;
static uint8_t preview_count,preview_phase=4;
static uint16_t preview_inputs[4];
uint8_t MoleNetPhase(void){return preview_phase;}
uint8_t MoleNetError(void){return 0;}
uint8_t MoleNetPreviewCount(void){return preview_count;}
uint16_t MoleNetPreviewInput(uint8_t i){return preview_inputs[i];}
void MoleVideoErrorScreen(void) {}
uint8_t SpiRamInitGetSize(void){return 2;}
void SpiRamReadInto(uint8_t b,uint16_t a,void *p,uint16_t n){assert((uint32_t)b*65536+a+n<=sizeof(spi_memory));spi_read_bytes+=n;if(a>=0xb000 && a<0xb000+11520 && n==32)++background_reads;memcpy(p,spi_memory+(uint32_t)b*65536+a,n);}
void SpiRamWriteFrom(uint8_t b,uint16_t a,const void *p,uint16_t n){assert((uint32_t)b*65536+a+n<=sizeof(spi_memory));spi_write_bytes+=n;memcpy(spi_memory+(uint32_t)b*65536+a,p,n);}
uint8_t SpiRamReadU8(uint8_t b,uint16_t a){uint8_t v;SpiRamReadInto(b,a,&v,1);return v;}
void SpiRamWriteU8(uint8_t b,uint16_t a,uint8_t v){SpiRamWriteFrom(b,a,&v,1);}
int pf_mount(FATFS *p){mounted=p;return 0;}
int pf_open(const char *name){
 if(file){fclose(file);file=0;}
 if(!strcmp(name,"MOLE.DAT") && !raw)return 1;
 file=fopen(name,"rb");if(!file)return 1;
 fseek(file,0,SEEK_END);mounted->fsize=ftell(file);rewind(file);return 0;
}
int pf_lseek(uint32_t p){return fseek(file,p,SEEK_SET);}
int pf_read(void *p,UINT n,UINT *got){long at=ftell(file),bad=4096+(raw?0:61980);*got=fread(p,1,n,file);++reads;
 if(corrupt && at<=bad && at+*got>bad)((uint8_t*)p)[bad-at]^=1;
 bad=8+(raw?0:61980);if(legacy && at<=bad && at+*got>bad)((uint8_t*)p)[bad-at]=1;
 return 0;}
static void MoleBlitRow(const uint8_t *s,uint8_t *d,uint8_t sx,uint8_t dx,uint8_t n){
 for(uint8_t i=0;i<n;++i){uint8_t c=(s[(sx+i)/2]>>(((sx+i)&1)?0:4))&15;if(c){uint8_t sh=((dx+i)&1)?0:4;d[(dx+i)/2]=(d[(dx+i)/2]&~(15<<sh))|(c<<sh);}}
}
static void FlushRun(uint16_t at,const uint8_t *slots,uint8_t n,uint8_t row);
#define main game_main
#include "../../MoleMania.c"
#undef main
#include "../../spi_video/mole_video.c"
#include "../../vs_game.h"
#include "../../vs_view.h"
static void FlushRun(uint16_t at,const uint8_t *slots,uint8_t n,uint8_t row){
 for(uint8_t i=0;i<n;++i)SpiRamWriteFrom(1,at+i*4,pixels[slots[i]&127]+row,4);
}
/* The picture on screen, and the background tiles of its scene. */
#define SHOWN (spi_memory+65536+((uint32_t)live_framebuffer<<8))
#define CLEAN_TILES (spi_memory+(uint32_t)bank*65536+CLEAN_IDS)
static void dump(void){
 for(uint8_t i=0;postponed;++i){assert(i<8);MoleVideoBegin();MoleVideoPresent();} // cells over the limit follow in later fields
 if(getenv("MOLE_BASELINE")){++snapshots;return;}
 assert(!live_error);char name[64];sprintf(name,"snapshot-%03u.bin",snapshots++);FILE *f=fopen(name,"wb");assert(f);
 fwrite(&scene_id,1,1,f);fwrite(&visible,1,1,f);fwrite(mole_sprites,1,128,f);
 uint8_t palettes[360];for(unsigned i=0;i<360;++i)palettes[i]=attributes[i]&7;
 fwrite(CLEAN_TILES,1,360,f);fwrite(palettes,1,360,f);fwrite(live_palette,1,128,f);
 fwrite(SHOWN,1,11520,f);fclose(f);
}
static void tick(uint16_t pad,uint16_t pressed){MoleVideoBegin();update_gameplay(pad,pressed);MoleVideoPresent();assert(!live_error);}
/* A new layer, text and cells over the limit follow in the next fields. */
static uint8_t settle(const MoleVs *v,uint8_t seat){
 uint8_t fields=0,latest=0;
 do{
  MoleVideoBegin();MoleVsDraw(v,seat);MoleVideoPresent();assert(!live_error && fields<8);
  ++fields;if(live_count)latest=fields;
 }while(fields<3 || postponed);
 return latest;
}
static void walk(uint16_t pad){tick(pad,0);for(unsigned i=0;i<100 && (player_x!=target_x || player_y!=target_y || moving_ball!=BALL_NONE);++i)tick(pad&BTN_B,0);}
static void dig(void){tick(BTN_A,BTN_A);for(unsigned i=0;i<24;++i)tick(0,0);assert(player_action==ACTION_NONE);dump();}
static void reset_video(void){
 live_error=scene_id=live_count=previous_count=new_scene=0;file_base=0;
 bank=resident[0]=resident[1]=tile_count=other_tiles=0;live_framebuffer=FRAMEBUFFER>>8;
 assert(MoleVideoInit());
}
#ifndef MOLE_BASELINE_BUILD
#include "../../tools/sprite_coverage_fixture.c"
#endif
#include "../../tools/quest_gameplay_fixture.c"
#include "../../tools/tutorial_signs_fixture.c"
#include "../../tools/room12_gameplay_fixture.c"
#include "../../tools/room13_gameplay_fixture.c"
#include "../../tools/room14_gameplay_fixture.c"
#include "../../tools/room15_gameplay_fixture.c"
#include "../../tools/incremental_render_fixture.c"
#include "../../tools/boss_gameplay_fixture.c"
static void verify_vs_background(const MoleVs *v,uint8_t seat){
 uint8_t background[360],frame[11520];
 memcpy(background,CLEAN_TILES,sizeof(background));
 memcpy(frame,SHOWN,sizeof(frame));
 // First use the retained background, then force a complete redraw.
 for(uint8_t full=0;full<2;++full){
  if(full)MoleVideoTransition();
  MoleVideoBegin();MoleVsDraw(v,seat);MoleVideoPresent();assert(!live_error);
  assert(!memcmp(background,CLEAN_TILES,sizeof(background)));
  assert(!memcmp(frame,SHOWN,sizeof(frame)));
 }
}
/* A round may end while Muddy is in the tunnels. Nothing of it may be left when
 * the same arena is played again. */
static void verify_same_arena_again(void){
 for(uint8_t match=0;match<2;++match){
  MoleVs v;MoleVsInit(&v,1234);v.stage=3;
  v.phase=VS_STAGE;settle(&v,0);v.phase=VS_READY;settle(&v,0);v.phase=VS_PLAY;settle(&v,0);
  v.under=1;v.muddy.x=match?96:32;v.muddy.y=match?64:32;if(!match)v.tunnels[2]=255;
  settle(&v,0);
  assert(scene_id==MOLE_SPI_VS_SCENE_FIRST+7 && visible);
  if(match){verify_vs_background(&v,0);dump();}
  v.phase=VS_TURN;settle(&v,0);
 }
 puts("PASS VS arena played again: the tunnels keep nothing of the last round");
}
int main(void){
 reset_video();
 verify_quest_gameplay();
 verify_tutorial_signs();
 verify_room12();
 verify_room13();
 verify_room14();
 verify_room15();
 verify_incremental_render();
 verify_boss();
 for(uint8_t scene=1;scene<=MOLE_SPI_SCENE_COUNT;++scene){MoleVideoBegin();MoleVideoScene(scene);MoleVideoSprites(0);MoleVideoPresent();dump();}
 void (*rooms[])(void)={start_gameplay,start_room2,start_room3,start_room4,start_room5,start_room6,start_room7,start_room8,start_room9,start_room10,start_room11};
 for(unsigned i=0;i<11;++i){MoleVideoBegin();rooms[i]();MoleVideoPresent();dump();}
 assert(mole_sprites[20].x>=160 && mole_sprites[28].x>=160);
 assert(mole_sprites[8].x<160 && mole_sprites[12].x<160 && mole_sprites[16].x<160);
 MoleVideoBegin();start_gameplay();start_room9();room5_enemies[0].alive=room5_enemies[1].alive=0;MoleVideoPresent();dump();
 walk(BTN_RIGHT);walk(BTN_RIGHT);walk(BTN_RIGHT);dig();walk(BTN_RIGHT);
 walk(BTN_DOWN);walk(BTN_DOWN);walk(BTN_DOWN);dig();walk(BTN_UP);walk(BTN_UP);
 tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(held_ball==0);walk(BTN_B|BTN_DOWN);walk(BTN_B|BTN_DOWN);tick(0,0);dump();
 walk(BTN_LEFT);walk(BTN_UP);for(unsigned i=0;i<4;++i)walk(BTN_RIGHT);
 walk(BTN_DOWN);walk(BTN_RIGHT);walk(BTN_UP);walk(BTN_LEFT);walk(BTN_UP);walk(BTN_RIGHT);
 assert(room9_door_open && !room_balls[0].active);dump();
 // Enter room 10 through the destroyed room 9 door, then return west.
 walk(BTN_RIGHT);walk(BTN_RIGHT);assert(current_room==ROOM_CABBAGE_PUZZLE);
 tick(BTN_LEFT,0);assert(current_room==ROOM_CABBAGE_TUTORIAL && room9_door_open);
 tick(BTN_RIGHT,0);assert(current_room==ROOM_CABBAGE_PUZZLE);dump();
 for(unsigned i=0;i<ROOM10_ENEMY_COUNT;++i)room5_enemies[i].alive=0;
 assert(room_ball_count()==4 && room_fixed_ball_hole(7,2) && room_fixed_ball_hole(8,7));
 assert(!below_cell_is_solid(3,3) && below_cell_is_solid(7,3));
 assert(!read_room_solid(1,6,3) && read_room_solid(1,8,2));
 // Move the entry cabbage aside, tunnel east, and resurface below the ball.
 walk(BTN_RIGHT);walk(BTN_RIGHT);walk(BTN_RIGHT);dig();
 assert(mole_sprites[24].x==142);tick(0,0);assert(mole_sprites[24].x==142);
 walk(BTN_RIGHT);walk(BTN_RIGHT);walk(BTN_RIGHT);dig();
 walk(BTN_UP);walk(BTN_RIGHT);tick(BTN_RIGHT,0);tick(BTN_B,BTN_B);
 assert(player_action==ACTION_BALL_GRAB && held_ball==0);
 for(unsigned i=0;i<BALL_CHARGE_TICKS;++i)tick(BTN_B,0);dump();
 tick(BTN_B|BTN_LEFT,0);
 for(unsigned i=0;i<60;++i)tick(0,0);
 assert(room_balls[0].cell_x==6 && room_balls[0].cell_y==2 && room_balls[0].active);dump();
 walk(BTN_DOWN);walk(BTN_LEFT);walk(BTN_UP);walk(BTN_UP);
 assert(room10_door_open && !room_balls[0].active);dump();
 for(unsigned i=0;i<60;++i)tick(0,0);assert(!room_balls[0].active);
 walk(BTN_UP);assert(player_cell_x==6 && player_cell_y==0);
 // Cabbages persist independently in the two rooms and survive death.
 room10_collected_cabbages=1;room9_collected_cabbages=2;
 MoleVideoBegin();start_room10();MoleVideoPresent();
 assert(!room_balls[0].active && !room_balls[1].active && room_balls[2].active && room10_door_open);
 MoleVideoBegin();reset_room5_after_death();MoleVideoPresent();
 assert(current_room==ROOM_CABBAGE_PUZZLE && !room10_door_open && room_balls[0].active && !room_balls[1].active);
 assert(room9_collected_cabbages==2 && room9_door_open);dump();
 // Sink all three room 10 cabbages using the actual movement update.
 room10_collected_cabbages=0;quest_cabbages=1;player_health=2;
 MoleVideoBegin();start_room10();MoleVideoPresent();
 for(unsigned i=0;i<ROOM10_ENEMY_COUNT;++i)room5_enemies[i].alive=0;
 for(unsigned i=1;i<4;++i){
  room_balls[i].cell_x=6;room_balls[i].cell_y=2;
  room_balls[i].pixel_x=96;room_balls[i].pixel_y=32;
  MoleVideoBegin();begin_ball_motion(i,7,2,BALL_MOTION_PUSH_PULL);MoleVideoPresent();
  for(unsigned t=0;t<35;++t)tick(0,0);
  assert(!room_balls[i].active);
 }
 assert(room10_collected_cabbages==7 && quest_cabbages==4 && player_health==2 && room9_collected_cabbages==2);dump();
 MoleVideoBegin();start_room10();MoleVideoPresent();
 assert(!room_balls[1].active && !room_balls[2].active && !room_balls[3].active);dump();
 // Room 10's north handoff and return preserve its cleared door.
 MoleVideoBegin();room10_door_open=1;start_route_room(ROOM_CABBAGE_PUZZLE,6,0);MoleVideoPresent();
 tick(BTN_UP,0);assert(current_room==ROOM_HEART_GROVE && player_cell_x==6 && player_cell_y==8);
 assert(room5_enemies[0].direction_y==1 && room5_enemies[1].direction_y==-1 && room5_enemies[2].direction_x==-1);
 tick(BTN_DOWN,0);assert(current_room==ROOM_CABBAGE_PUZZLE && room10_door_open && !room_balls[0].active);
 tick(BTN_UP,0);assert(current_room==ROOM_HEART_GROVE);dump();
 for(unsigned i=0;i<ROOM11_ENEMY_COUNT;++i)room5_enemies[i].alive=0;
 assert(ball_target_blocked(1,0,5) && !room11_door_open);
 walk(BTN_UP);walk(BTN_RIGHT);walk(BTN_RIGHT);walk(BTN_UP);
 assert(room_balls[0].cell_x==8 && room_balls[0].cell_y==5);dump();
 dig();walk(BTN_UP);walk(BTN_LEFT);dig();
 tick(BTN_RIGHT,0);tick(BTN_B,BTN_B);assert(held_ball==0);
 for(unsigned i=0;i<BALL_CHARGE_TICKS;++i)tick(BTN_B,0);dump();
 tick(BTN_B|BTN_LEFT,0);for(unsigned i=0;i<150;++i)tick(0,0);
 assert(room11_door_open && !room_balls[0].active);dump();
 // Pull the alcove cabbage aside, tunnel behind it, and collect the heart.
 player_health=1;
 walk(BTN_RIGHT);walk(BTN_UP);walk(BTN_UP);
 walk(BTN_LEFT);walk(BTN_LEFT);walk(BTN_LEFT);
 tick(BTN_B,BTN_B);assert(held_ball==2);walk(BTN_B|BTN_RIGHT);tick(0,0);
 dig();walk(BTN_LEFT);walk(BTN_LEFT);dig();walk(BTN_LEFT);tick(0,0);
 assert(room11_heart_collected && player_health==PLAYER_MAX_HEALTH);dump();
 MoleVideoBegin();start_room11();MoleVideoPresent();
 assert(room11_door_open && room11_heart_collected && !room_balls[0].active);dump();
 MoleVideoBegin();reset_room5_after_death();MoleVideoPresent();
 assert(current_room==ROOM_HEART_GROVE && !room11_door_open && room11_heart_collected && room_balls[0].active);dump();
 MoleVideoBegin();pause_gameplay();MoleVideoPresent();dump();
 MoleVideoBegin();resume_gameplay();MoleVideoPresent();dump();
 // Every Quest source tile, four flips, pixel offsets and clipping.
 for(unsigned flags=0;flags<4;++flags)for(unsigned t=0;t<MOLE_QUEST_SPRITE_COUNT;++t){
  MoleVideoBegin();for(unsigned i=0;i<32;++i)mole_sprites[i].x=160;
  mole_sprites[0]=(struct MoleSprite){(t%3==0)?252:71,(t%5==0)?252:43,t,flags};
  MoleVideoSprites(1);MoleVideoPresent();dump();
 }
 MoleVideoBegin();start_room9();MoleVideoPresent();
 unsigned before=reads;
 for(unsigned i=0;i<12;++i){MoleVideoBegin();draw_room();MoleVideoPresent();assert(!live_error);}
 assert(reads==before);dump();
 // A room reset after many digs must batch background edits without cache loss.
 MoleVideoBegin();for(uint8_t y=0;y<9;++y)for(uint8_t x=0;x<10;++x)add_room_hole(x,y);draw_room();MoleVideoPresent();dump();
 MoleVideoBegin();reset_room5_after_death();MoleVideoPresent();dump();
 // Real VS rendering on both local views of all sixteen original arenas. Each
 // view plays alone, as on its own console.
 MoleVs match;unsigned swaps=0,longest=0;
 for(unsigned stage=0;stage<16;stage++)for(unsigned seat=0;seat<2;seat++){
  MoleVsInit(&match,1234);match.stage=stage;
  uint16_t both[2]={256,256},none[2]={0,0};
  MoleVsStep(&match,both);MoleVsStep(&match,none);MoleVsStep(&match,both);
  MoleVsStep(&match,none);MoleVsStep(&match,both);assert(match.phase==VS_PLAY);
  settle(&match,seat);unsigned loaded=reads;uint8_t shown=scene_id;
  for(unsigned frame=0;frame<960;frame++){
   uint16_t pads[2]={(frame%65<32?128:16)|(frame%71==0?256:0),
     (frame%61<30?64:32)|(frame%47==0?1:0)};
   MoleVsStep(&match,pads);
   {
    MoleVideoBegin();MoleVsDraw(&match,seat);
    if(!frame)for(uint8_t c=0;c<63;c++)if(MoleVsFlags(&match,c)&4){
     // Unchanged original holes must retain their original graphics.
     for(uint8_t dy=0;dy<2;dy++)for(uint8_t dx=0;dx<2;dx++){
      uint8_t x=1+(c%9)*2+dx,y=3+(c/9)*2+dy;
      assert(MoleVideoGetTile(x,y)==SpiRamReadU8(bank,TEMPLATE_IDS+y*20+x));
     }
    }
    MoleVideoPresent();if(live_error){printf("VS render error %u stage %u frame %u seat %u scene %u peak %u count %u\n",live_error,stage,frame,seat,scene_id,live_peak,live_count);fflush(stdout);}assert(!live_error);
    // Digging and surfacing show the other layer, complete, without the SD card.
    uint8_t swapped=match.phase==VS_PLAY && scene_id!=shown;
    if(match.phase==VS_PLAY)assert(reads==loaded);
    swaps+=swapped;shown=scene_id;
    if(swapped || frame==0 || frame==60 || frame==120 || frame==179 || frame==600 || frame==959){uint8_t more=settle(&match,seat);if(swapped && more>longest)longest=more;verify_vs_background(&match,seat);dump();}
   }
  }
 }
 assert(swaps>=32);
 verify_same_arena_again();
 printf("PASS VS layers: %u changes between surface and tunnels without an SD read, complete within %u more fields\n",swaps,longest);
 // Directional bodies/actions and Maggie's complete visit, including overlaps.
 MoleVsInit(&match,1234);match.phase=VS_PLAY;match.stage=0;match.under=0;
 match.held=255;match.muddy.x=64;match.muddy.y=48;match.jinbe.x=80;match.jinbe.y=48;
 for(unsigned d=0;d<4;++d)for(unsigned action=0;action<4;++action)for(unsigned frame=0;frame<52;frame+=4){
  match.muddy.dir=match.jinbe.dir=d;match.round_ticks=frame;match.frame=frame;
  match.muddy.x=65;match.jinbe.x=81;
  match.hoe_state=action==0?VS_HOE_HELD:action==1?VS_HOE_SWING:action==2?VS_HOE_WINDUP:VS_HOE_DROPPED;
  match.jinbe.cooldown=52-frame;match.hoe_tick=12-frame%12;match.hoe_x=96;match.hoe_y=64;
  MoleVideoBegin();MoleVsDraw(&match,0);MoleVideoPresent();assert(!live_error);dump();
 }
 match.hoe_state=VS_HOE_HELD;match.jinbe.cooldown=0;
 for(unsigned age=0;age<415;age+=8){match.round_ticks=900+age;match.maggie_tick=415-age;match.maggie=42;
  MoleVideoBegin();MoleVsDraw(&match,0);MoleVideoPresent();assert(!live_error);dump();
 }
 // Local previews alter only the local body, with bounded replay and stalls.
 MoleVsInit(&match,1234);match.phase=VS_PLAY;match.stage=0;match.held=255;
 match.muddy.x=32;match.muddy.y=32;match.muddy.dir=VS_RIGHT;
 match.jinbe.x=80;match.jinbe.y=48;match.jinbe.dir=VS_RIGHT;
 for(uint8_t seat=0;seat<2;++seat){
  MoleVs canonical=match;struct MoleSprite confirmed[32];
  MoleVideoBegin();MoleVsDraw(&match,seat);MoleVideoPresent();memcpy(confirmed,mole_sprites,sizeof(confirmed));
  preview_count=2;preview_inputs[0]=preview_inputs[1]=128;
  MoleVideoBegin();MoleVsDrawPredicted(&match,seat,128,1);MoleVideoPresent();assert(!live_error);dump();
  assert(!memcmp(&canonical,&match,sizeof(match)));
  uint8_t local=seat?4:0,remote=seat?0:4;
  assert(mole_sprites[local].x>confirmed[local].x && mole_sprites[local].x<=confirmed[local].x+6);
  assert(!memcmp(mole_sprites+remote,confirmed+remote,4*sizeof(struct MoleSprite)));
  for(uint8_t i=0;i<8;++i){MoleVideoBegin();MoleVsDrawPredicted(&match,seat,128,0);MoleVideoPresent();}
  assert(!memcmp(mole_sprites,confirmed,sizeof(confirmed)));
  for(uint16_t guard=1;guard<=256;guard<<=1)if(guard&(256|1|8|4)){
   MoleVideoBegin();MoleVsDrawPredicted(&match,seat,128|guard,1);MoleVideoPresent();
   assert(!memcmp(mole_sprites,confirmed,sizeof(confirmed)));
  }
  preview_inputs[0]=256;MoleVideoBegin();MoleVsDrawPredicted(&match,seat,128,1);MoleVideoPresent();
  assert(!memcmp(mole_sprites,confirmed,sizeof(confirmed)));
  assert(!memcmp(&canonical,&match,sizeof(match)));
 }
 preview_count=0;
 puts("PASS local display preview: both roles, pending inputs, remote body unchanged, action guards, stall fallback and immutable world");
 // Every VS sprite, four orientations, through the native compositor.
 for(unsigned flags=0;flags<4;flags++)for(unsigned t=MOLE_QUEST_SPRITE_COUNT;t<MOLE_SPI_SPRITE_COUNT;t++){
  MoleVideoBegin();MoleVsDraw(&match,0);for(unsigned i=0;i<32;i++)mole_sprites[i].x=160;
  mole_sprites[0]=(struct MoleSprite){71,43,t,flags};MoleVideoPresent();dump();
 }
 // Exercise loading solely from the UZE trailer, then reject corrupted data.
 raw=0;reset_video();MoleVideoBegin();start_gameplay();MoleVideoPresent();dump();
 corrupt=1;live_error=0;file_base=0;assert(!MoleVideoInit() && live_error==9);
 corrupt=0;legacy=1;live_error=0;file_base=0;assert(!MoleVideoInit() && live_error==3);
 FILE *metrics=fopen(getenv("MOLE_BASELINE")?"cache-baseline.json":"cache-optimized.json","w");assert(metrics);
 fprintf(metrics,"{\"peak\":%u,\"background_reads\":%u,\"spi_read_bytes\":%u,\"spi_write_bytes\":%u}\n",live_peak,background_reads,spi_read_bytes,spi_write_bytes);fclose(metrics);
#ifndef MOLE_BASELINE_BUILD
 raw=1;legacy=0;reset_video();verify_cell_limit();
 verify_sprite_coverage();
#endif
 printf("PASS native SPI backend: %u snapshots, peak %u/%u tiles, bundle fallback and CRC rejection\n",snapshots,live_peak,CACHE_TILES);
 return 0;
}
'''
    if game_source:
        code=code.replace('"../../MoleMania.c"','"'+Path(game_source).resolve().as_posix()+'"')
    code=code.replace('"../../','"'+ROOT.as_posix()+'/')
    (OUT/'backend.c').write_text(code)
    for name in ('MOLE.DAT','MOLEMANI.UZE'):
        shutil.copyfile(ROOT/'default/spi'/name,OUT/name)
    if generate_only:return OUT
    compiler=cc or shutil.which('gcc') or 'C:/mingw32/bin/gcc.exe'
    exe=OUT/('backend.exe' if os.name=='nt' else 'backend')
    command=[compiler,'-std=gnu99','-O2','-g','-DMOLE_SPI_VIDEO=1','-I'+str(OUT),'-I'+str(ROOT),str(OUT/'backend.c'),str(ROOT/'vs_game.c'),str(ROOT/'vs_view.c'),'-o',str(exe)]
    if os.name!='nt':command+=['-fsanitize=address,undefined']
    subprocess.run(command,check=True)
    subprocess.run([str(exe)],cwd=OUT,check=True)
    arrays,scenes=collect()
    source_sprites=arrays['packed_sprite_tiles']+sum(json.loads((ROOT/'data/vs_assets.json').read_text())['sprites'],[])
    verified=0
    paths=sorted(OUT.glob('snapshot-*.bin'))
    for path in paths:
        data=path.read_bytes()
        assert len(data)==12498, (path,len(data))
        scene,visible=data[:2]
        descriptors=data[2:130]
        ids=data[130:490];attrs=data[490:850];palette=data[850:978];frame=data[978:]
        bank=arrays[scenes[scene-1][2]]
        expected=bytearray(23040)
        for cell,tile in enumerate(ids):
            for y in range(8):
                at=(cell//20*8+y)*160+cell%20*8
                expected[at:at+8]=bytes(bank[tile*64+y*8:tile*64+y*8+8])
        if visible:
            for i in range(32):
                sx,sy,t,flags=descriptors[i*4:i*4+4]
                if sx>248:sx-=256
                if sy>248:sy-=256
                for yy in range(8):
                    for xx in range(8):
                        x,y=sx+xx,sy+yy
                        if 0<=x<160 and 0<=y<144:
                            source=t*64+(7-yy if flags&2 else yy)*8+(7-xx if flags&1 else xx)
                            color=source_sprites[source]
                            if color:expected[y*160+x]=color
        for y in range(144):
            for x in range(160):
                v=frame[y*80+x//2]
                index=(v>>(0 if x&1 else 4))&15
                actual=palette[attrs[y//8*20+x//8]*16+index]
                assert actual==expected[y*160+x],(path.name,scene,x,y,actual,expected[y*160+x])
        verified+=23040
    report=dict(snapshots=len(paths),pixels=verified,mismatches=0,scope='actual native C game/compositor with host SPI/FAT stubs; linked assembly tested separately')
    (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
    print('PASS original-RGB332 pixel oracle:',json.dumps(report))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc')
    parser.add_argument('--out',help='scratch directory, e.g. a RAM-backed filesystem')
    parser.add_argument('--game-source',help='alternate game source for before/after regression comparisons')
    args=parser.parse_args();main(args.cc,args.out,args.game_source)
