#include "render.h"
#include "storage/assets.h"
#ifdef __AVR__
#include <uzebox.h>
#include <avr/pgmspace.h>
#include "storage/music.h"
#else
#include <string.h>
#define PSTR(s) (s)
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define memcpy_P memcpy
uint8_t vram[768],ram_tiles[GAME_RAM_TILES*64];
static void SetTileTable(const void *p) { (void)p; }
#endif
#include "default/.build/game_assets.h"
#include "default/.build/ui_text.h"
#ifdef GAW_DUNGEON_COMBAT
#include "dungeon_combat.h"
#include "default/.build/dungeon_combat_meta.h"
static const uint8_t *active_sprite_palette;
#define ACTIVE_SPRITE_PALETTE active_sprite_palette
#else
#define ACTIVE_SPRITE_PALETTE sprite_palette
#endif
extern unsigned char ram_tiles[];
static uint16_t dirty[GAME_RAM_TILES],active_base;
static uint8_t used,old_room=255,old_map,old_dialog;
uint8_t game_jump_site(uint8_t room,uint8_t cell){
    if(room>=GAME_ROOM_COUNT)return 0;
    uint8_t end=game_asset_meta(META_JUMP_OFFSETS+room+1);
    for(uint8_t i=game_asset_meta(META_JUMP_OFFSETS+room);i<end;i++)if(game_asset_meta(META_JUMP_SITES+(uint16_t)i*2)==cell)return game_asset_meta(META_JUMP_SITES+(uint16_t)i*2+1);
    return 0;
}
uint8_t game_water_site(uint8_t room,uint8_t cell){
    if(room>=GAME_ROOM_COUNT)return 0;
    uint8_t end=game_asset_meta(META_WATER_SITE_OFFSETS+room+1);
    for(uint8_t i=game_asset_meta(META_WATER_SITE_OFFSETS+room);i<end;i++)if(game_asset_meta(META_WATER_SITES+i)==cell)return 1;
    return 0;
}
uint8_t game_burn_count(uint8_t room){return room==GAME_BURN_ROOM?68:room==GAME_STATUE_ROOM?45:room==GAME_CLEARING_ROOM?105:0;}
uint8_t game_statue(uint8_t room,uint8_t slot,Enemy *origin){
    if(!GAME_STATUES(room)||slot>=2)return 0;
    *origin=(Enemy){.x=pgm_read_byte(&statue_origins[room==GAME_APPROACH_ROOM][slot][0]),.y=pgm_read_byte(&statue_origins[room==GAME_APPROACH_ROOM][slot][1]),.kind=46};
    return 1; /* The environmental statue emits the existing source-20 shot. */
}
uint8_t game_burn_slot(uint8_t room,int16_t x,int16_t y) {
    if(!game_burn_count(room)||x<8||x>248||y<16||y>160)return 255;
    return game_asset_meta(META_BURN_INDEX+(uint16_t)(room==GAME_CLEARING_ROOM?2:room==GAME_STATUE_ROOM)*160+(((y-16)&240)|((x-8)>>4)));
}
static uint8_t map_tile(const Game *g,uint16_t pos) {
    uint8_t room=g->room;
    if(game_burn_count(room)&&pos<640){
        uint8_t slot=game_asset_meta(META_BURN_INDEX+(uint16_t)(room==GAME_CLEARING_ROOM?2:room==GAME_STATUE_ROOM)*160+(((pos>>6)<<4)|((pos&31)>>1)));
        if(slot!=255&&(g->burned[slot>>3]&(1<<(slot&7))))
            return pgm_read_byte(&burn_tiles[room==GAME_CLEARING_ROOM?2:room==GAME_STATUE_ROOM][((pos>>5)&1)*2+(pos&1)]);
    }
#ifdef GAW_DUNGEON_COMBAT
    return dungeon_map_tile(g,pos,game_asset_map(pos));
#else
    return game_asset_map(pos);
#endif
}

uint8_t game_neighbor(uint8_t room,uint8_t direction) {
    return game_asset_meta(META_WORLD_NEIGHBORS+(uint16_t)room*4+direction);
}

static uint8_t solid(uint8_t room,int16_t tx,int16_t ty) {
    uint8_t next;
    if(GAME_INTERIOR(room)&&ty>=20&&tx>=15&&tx<=18)return 0;
    if((ty<0||ty>=20)&&(tx<0||tx>=32))return 1;
    if(ty<0||ty>=20) {
        next=game_neighbor(room,ty<0?0:1);if(next==255)return 1;
        room=next;ty+=ty<0?20:-20;
    }
    if(tx<0||tx>=32) {
        next=game_neighbor(room,tx<0?2:3);if(next==255)return 1;
        room=next;tx+=tx<0?32:-32;
    }
#ifdef GAW_DUNGEON_COMBAT
    int8_t override=dungeon_collision(room,tx,ty);if(override>=0)return override;
#endif
    return game_asset_solid(room,tx,ty);
}
uint8_t game_solid(uint8_t room,int16_t tx,int16_t ty) {return solid(room,tx,ty);}
uint8_t game_enemy_solid(uint8_t room,int16_t tx,int16_t ty) {return solid(room,tx,ty);}
uint8_t game_shot_solid(uint8_t room,int16_t tx,int16_t ty){
    if(!solid(room,tx,ty))return 0;
    uint8_t end=game_asset_meta(META_WATER_OFFSETS+room+1);
    for(uint8_t i=game_asset_meta(META_WATER_OFFSETS+room);i<end;i++){
        uint8_t span=game_asset_meta(META_WATER_RUNS+(uint16_t)i*2+1),x=tx>>1;
        if(game_asset_meta(META_WATER_RUNS+(uint16_t)i*2)==(ty>>1)&&x>=(span&15)&&x<=(span>>4))return 0;
    }
    return 1;
}
void game_spawn(uint8_t room,uint8_t slot,Enemy *e) {
    e->x=e->y=e->kind=e->hp=0;
    if(!game_asset_spawns_ready())return;
    uint16_t at=META_WORLD_SPAWNS+(uint16_t)room*21+slot*3;
    e->x=game_asset_meta(at);
    e->y=game_asset_meta(at+1);
    e->kind=game_asset_meta(at+2);
    e->hp=e->kind==32||e->kind==39||e->kind==44||e->kind==51
#ifdef GAW_DUNGEON_COMBAT
        ||e->kind==67||e->kind==95
#endif
        ?6:e->kind==33?10:e->kind==36?4:e->kind==35||e->kind==38||e->kind==58
#ifdef GAW_DUNGEON_COMBAT
        ||e->kind==71
#endif
        ?2:e->kind==41?8:e->kind==42?12:e->kind==43?14:e->kind==46?12:0;
}
int8_t game_wave(uint8_t phase){return (int8_t)pgm_read_byte(fly_sine+phase);}
uint8_t game_loot(uint8_t kind,uint8_t random) {
    uint8_t row=kind==32?0:kind==33?1:kind==38?2:kind==39?3:kind==41?4:kind==42?5:kind==43?7:kind==46?8:kind==51?9:GAME_FLY(kind)?10:kind==44?11:6,at=(random>>5)*2;
#ifdef GAW_DUNGEON_COMBAT
    if(kind==71)row=0;
    if(kind==95)row=2;
#endif
    uint16_t entry=META_LOOT_TABLES+(uint16_t)row*16+at;
    return (random&31)<game_asset_meta(entry)?game_asset_meta(entry+1):0;
}
void game_video_init(void) { active_base=0;SetTileTable((const char *)world_tiles);old_room=255;used=old_map=old_dialog=0; }
static void tile(uint8_t x,uint8_t y,uint8_t t) { vram[(uint16_t)y*32+x]=t-active_base+GAME_RAM_TILES; }
static void text(uint8_t x,uint8_t y,uint16_t id) {
    uint16_t at=id&~UI_SPI_FLAG;
    uint8_t c,start=x,stack[8],pending=0;
    for(;;) {
        c=pending?stack[--pending]:(id&UI_SPI_FLAG)?game_asset_meta(META_UI_TEXT+at++):pgm_read_byte(ui_text_data+at++);
        if(!c)break;
        while(c>=128){
            stack[pending++]=pgm_read_byte(&ui_pairs[c-128][1]);
            c=pgm_read_byte(&ui_pairs[c-128][0]);
        }
        if(c=='\n') {x=start;++y;continue;}
        if(c<32||c>95)c='?';
        tile(x++,y,pgm_read_byte(&font_tiles[c-32]));
    }
}
static void heading(uint8_t x,uint8_t y,const char *s) {
    uint8_t c;
    while((c=pgm_read_byte(s++))){
        if(c==' '){tile(x++,y,pgm_read_byte(font_tiles));continue;}
        uint8_t id=pgm_read_byte(&title_font_tiles[c-32]),glyph=pgm_read_byte(&font_tiles[c-32]);
        for(uint8_t i=0;i<64;i++)ram_tiles[(uint16_t)id*64+i]=pgm_read_byte(&world_tiles[glyph][i])?0x3f:0;
        vram[(uint16_t)y*32+x++]=id;
    }
}
#ifdef GAW_DUNGEON_PREVIEW
static void preview_text(uint8_t x,uint8_t y,const char *s){
    uint8_t c;
    while((c=pgm_read_byte(s++)))tile(x++,y,pgm_read_byte(&font_tiles[c-32]));
}
#endif
static void number(uint8_t x,uint8_t y,uint8_t value) {
    tile(x,y,pgm_read_byte(&font_tiles[value>=100?16+value/100:0]));
    tile(x+1,y,pgm_read_byte(&font_tiles[value>=10?16+(value/10)%10:0]));
    tile(x+2,y,pgm_read_byte(&font_tiles[16+value%10]));
}
static uint16_t dialog_text(uint8_t id) {
    /* Keep the ID lookup in program memory; AVR switch conversion otherwise
     * creates an initialized SRAM table for these integer return values. */
    static const uint16_t ids[] PROGMEM={
        [TALK_NORTH]=UI_IF_YOU_HEAD_NORTH_YOU_WILL_ENCOUNTER_STRONGER_BE,
        [TALK_SALUM]=UI_I_M_FROM_SALUM_A_TOWN_TO_THE_SOUTHEAST_WHEN_THE_,
        [TALK_CRYSTALS]=UI_DEATH_ADDER_HID_THE_NINE_CRYSTALS_IN_NINE_DIFFER,
        [TALK_MONSTERS]=UI_SOME_HAVE_SEEN_DEATH_ADDER_S_MONSTERS_NEAR_MILUV,
        [TALK_LUCK]=UI_GOOD_LUCK,
        [TALK_KING]=UI_DEATH_ADDER_KILLED_THE_KING_OF_FIREWOOD_AND_PRIN,
        [TALK_PAID_INN]=UI_REST_20_HORNS,
        [TALK_INN_POOR]=UI_YOU_DON_T_HAVE_ENOUGH_HORNS,
        [TALK_APPLE]=UI_USE_GOLDEN_APPLE,
        [TALK_FULL_LIFE]=UI_LIFE_ALREADY_FULL,
        [TALK_INN]=UI_WELCOME_YOU_CAN_STAY_AT_OUR_INN_FREE_OF_CHARGE_R,
        [TALK_RESTED]=UI_YOUR_LIFE_IS_RESTORED_SAFE_TRAVELS,
        [TALK_SAVE]=UI_SAVE_YOUR_PROGRESS_RESUME_OUTSIDE_THIS_BUILDING,
        [TALK_SAVED]=UI_PROGRESS_SAVED_CHOOSE_CONTINUE_FROM_THE_TITLE_SC,
        [TALK_SAVE_FAILED]=UI_COULD_NOT_SAVE_EEPROM_MUST_BE_FORMATTED_AND_HAVE,
        [TALK_TITLE]=UI_RETURN_TO_THE_TITLE_UNSAVED_PROGRESS_WILL_BE_LOS,
        [TALK_NEW_GAME]=UI_START_A_NEW_GAME_YOUR_CHECKPOINT_WILL_STAY_UNTIL,
        [TALK_POOR]=UI_YOU_DON_T_HAVE_ENOUGH_HORNS,
        [TALK_FULL]=UI_YOU_CANNOT_CARRY_ANY_MORE,
        [TALK_BOUGHT]=UI_THANK_YOU_YOUR_ITEM_IS_IN_INVENTORY,
        [TALK_FEATHER]=UI_USE_YOUR_MAGIC_FEATHER_RETURN_TO_CHECKPOINT_OR_S,
        [TALK_EMPTY]=UI_YOU_DON_T_HAVE_THIS_ITEM,
        [TALK_OUTDOORS]=UI_THE_FEATHER_WORKS_OUTDOORS_LEAVE_THE_BUILDING_FI,
        [TALK_OIL]=UI_OIL_LIGHTS_DARK_ROOMS_KEEP_IT_FOR_LATER,
        [0]=UI_KEYS_OPEN_LOCKED_DOORS_KEEP_THEM_FOR_LATER,
        [TALK_SHOP]=UI_KEYS_OPEN_LOCKED_DOORS_KEEP_THEM_FOR_LATER,
        [TALK_ITEMS]=UI_KEYS_OPEN_LOCKED_DOORS_KEEP_THEM_FOR_LATER,
        [TALK_KEYS]=UI_KEYS_OPEN_LOCKED_DOORS_KEEP_THEM_FOR_LATER,
    };
    return pgm_read_word(ids+(id<=TALK_FULL_LIFE?id:TALK_KEYS));
}
static int8_t sprite_x(const int8_t *cell) {
    uint8_t x=*cell&63;
    return x&32?(int8_t)x-64:x;
}
#ifdef __AVR__
void game_sprite_span(uint8_t *out,const uint8_t *row,const uint8_t *palette,
                      uint8_t col,uint8_t count,uint8_t mode);
void game_sprite_cell(uint8_t x,uint8_t y,const uint8_t *pattern,
                      const uint8_t *palette,uint8_t mode);
void game_sprite_copy_tile(uint8_t *out,const uint8_t *flash_tile);
uint8_t game_sprite_needed(int16_t x,int16_t y,const int8_t *pose,uint16_t *needed);
uint8_t game_sprite_prepare(const uint16_t *needed,uint8_t count,uint8_t used,
                            uint16_t *dirty,const uint8_t *flash_base);
#else
static void game_sprite_span(uint8_t *out,const uint8_t *row,const uint8_t *palette,
                             uint8_t col,uint8_t count,uint8_t mode){
    do{
        uint8_t c=row[col>>1];c=col&1?c&15:c>>4;
        if(c){uint8_t color=palette[c];*out=mode&2?(color&63)|128:color;}
        ++out;col+=mode&1?-1:1;
    }while(--count);
}
#endif
static void sprite(int16_t x,int16_t y,uint8_t id,uint8_t remote) {
    int8_t pose[SPRITE_POSE_BYTES];
    uint8_t hot=pgm_read_byte(sprite_pose_hot_offsets+id);
    if(hot!=255){
        const uint8_t *source=sprite_pose_hot_data+hot;
        memcpy_P(pose,source,1+3*(pgm_read_byte(source)&127));
    }else game_asset_copy_meta(META_SPRITE_POSES+(uint16_t)id*SPRITE_POSE_BYTES,pose,sizeof pose);
    uint8_t n=pose[0]&127,i,xx,yy,count=0;
    /* The helpers retain no pointer: admission finishes before art is read. */
    union {uint16_t needed[24];uint8_t pattern[32];} work;
    /* Admit a complete pose or skip it; never display a clipped half-actor
     * when the fixed SRAM tile pool is exhausted. */
#ifdef __AVR__
    count=game_sprite_needed(x,y,pose,work.needed);
#else
    for(i=0;i<n;i++) {
        const int8_t *cell=pose+1+3*i;
        int16_t sx=x+sprite_x(cell),sy=y+(int8_t)cell[1];
        int16_t tx,ty;
        for(ty=sy>>3;ty<=(sy+7)>>3;ty++)for(tx=sx>>3;tx<=(sx+7)>>3;tx++) {
            uint16_t pos;uint8_t j;
            if(tx<0||tx>=32||ty<0||ty>=20)continue;
            pos=ty*32+tx;if(vram[pos]<GAME_RAM_TILES)continue;
            for(j=0;j<count;j++)if(work.needed[j]==pos)break;
            if(j==count)work.needed[count++]=pos;
        }
    }
#endif
    if(used+count>GAME_RAM_TILES)return;
#ifdef __AVR__
    used=game_sprite_prepare(work.needed,count,used,dirty,world_tiles[active_base]);
#else
    for(i=0;i<count;i++) {
        uint16_t pos=work.needed[i];uint8_t t=vram[pos];
        memcpy_P(ram_tiles+(uint16_t)used*64,world_tiles[active_base+t-GAME_RAM_TILES],64);
        dirty[used]=pos;vram[pos]=used++;
    }
#endif
    for(i=0;i<n;i++) {
        const int8_t *cell=pose+1+3*i;
        int16_t sx=x+sprite_x(cell),sy=y+(int8_t)cell[1];
        uint8_t t=cell[2],flags=(uint8_t)cell[0]>>6;
        game_asset_sprite((uint16_t)t+(pose[0]&128),work.pattern);
#ifdef __AVR__
        if(sx>=0&&sx<=248&&sy>=0&&sy<=152){
            game_sprite_cell(sx,sy,work.pattern,ACTIVE_SPRITE_PALETTE,flags|(remote?4:0));
            continue;
        }
#endif
        for(yy=0;yy<8;yy++) {
            int16_t py=sy+yy;uint8_t end=sx+8>256?256-sx:8;
            if(py<0||py>=160||sx>=256||sx+8<=0)continue;
            xx=sx<0?-sx:0;
            while(xx<end) {
                int16_t px=sx+xx;
                uint8_t span=8-(px&7),dest=vram[(py>>3)*32+(px>>3)];
                uint8_t *out=ram_tiles+(uint16_t)dest*64+(py&7)*8+(px&7);
                if(span>end-xx)span=end-xx;
                game_sprite_span(out,work.pattern+(flags&2?7-yy:yy)*4,ACTIVE_SPRITE_PALETTE,
                                 flags&1?7-xx:xx,span,(flags&1)|(remote?2:0));
                xx+=span;
            }
        }
    }
}
static void render(Game *g) {
#ifdef GAW_DUNGEON_COMBAT
    active_sprite_palette=dungeon_palettes[pgm_read_byte(dungeon_room_palette+g->room)];
#endif
    uint16_t i,base=g->title?0:pgm_read_word(&world_bases[g->room]);uint8_t drawn=0,redraw=g->room_changed;g->room_changed=0;
    if(base!=active_base){active_base=base;SetTileTable((const char *)world_tiles[base]);old_room=255;}
    if(g->title){
        for(i=0;i<768;i++)vram[i]=pgm_read_byte(&font_tiles[0])-active_base+GAME_RAM_TILES;
        heading(11,4,PSTR("GOLDEN AXE"));heading(12,6,PSTR("WARRIOR"));
        if(g->title==1){
            text(10,13,UI_SOLO);text(10,15,UI_UZENET);
            text(8,13+g->menu*2,UI_CURSOR);
            text(7,20,UI_CHOOSE_YOUR_ADVENTURE);
        }else{
            text(12,9,g->title_mode?UI_UZENET:UI_SOLO);
            text(10,13,g->has_save?UI_CONTINUE:UI_NO_CHECKPOINT);
            text(10,15,UI_NEW_GAME);text(10,17,UI_BACK);
            text(8,13+g->menu*2,UI_CURSOR);text(12,20,UI_B_BACK);
        }
        text(7,22,UI_A_OR_START_CONFIRM);
#ifdef __AVR__
        if(music_status){text(5,23,UI_MUSIC_LOAD_ERROR);number(23,23,music_status);}
#endif
        old_room=255;old_map=old_dialog=used=0;return;
    }
    if(!game_asset_room(g->room)){
        for(i=0;i<768;i++)tile(i&31,i>>5,pgm_read_byte(font_tiles));
        text(5,11,UI_ASSET_LOAD_ERROR);number(23,11,asset_status);
        text(5,14,UI_A_RETRY_START_TITLE);
        old_room=255;used=0;return;
    }
    if(g->map_open) {
        for(i=0;i<768;i++)vram[i]=pgm_read_byte(&font_tiles[0])-active_base+GAME_RAM_TILES;
        text(12,2,UI_AREA_MAP);text(9,22,UI_SELECT_TO_CLOSE);
        text(5,18,UI_YOU_VISITED);text(5,19,UI_UNEXPLORED);
        if(GAME_INTERIOR(g->room))text(8,20,g->room==GAME_NORTH_HOUSE?UI_INSIDE_HOUSE:UI_INSIDE_VILLAGE);
        for(i=0;i<sizeof world_ids/sizeof world_ids[0];i++) {
            if(GAME_INTERIOR(i))continue;
            uint8_t id=pgm_read_byte(&world_ids[i]),x=4*(id&15),y=5+2*((id>>4)-6);
            text(x,y,i==(GAME_INTERIOR(g->room)?GAME_INTERIOR_PARENT(g->room):g->room)?UI_SYMBOL:game_visited(g,i)?UI_SYMBOL_2:UI_SYMBOL_3);
            if(game_neighbor(i,1)!=255)text(x+1,y+1,UI_VERTICAL);
            if(game_neighbor(i,3)!=255)text(x+3,y,UI_HORIZONTAL);
        }
        used=0;old_map=1;return;
    }
    if(old_room!=g->room||redraw||old_map) {
        for(i=0;i<768;i++) vram[i]=map_tile(g,i)+GAME_RAM_TILES;
        for(i=0;i<4*17;i++)tile(15+i%17,20+i/17,pgm_read_byte(&font_tiles[0]));
        old_room=g->room;
        old_map=0;
    } else {
        for(i=0;i<used;i++)vram[dirty[i]]=map_tile(g,dirty[i])+GAME_RAM_TILES;
        /* While open, the dialogue covers these rows again after sprites.
         * Restore its underlay only when closing, rather than the whole room
         * every frame while a co-op battle continues behind it. */
        if(old_dialog&&!g->dialog)for(i=13*32;i<20*32;i++)vram[i]=map_tile(g,i)+GAME_RAM_TILES;
    }
    used=0;
    old_dialog=g->dialog;
    for(i=9*32;i<12*32;i++)vram[i]=map_tile(g,i)+GAME_RAM_TILES;
    /* Reserve the player's complete pose before admitting enemies. */
    if(g->death_timer||(g->health&&!(g->invincible&4))) {
        uint8_t id=g->attack?pgm_read_byte(&hero_attack[g->direction][24-g->attack]):pgm_read_byte(&hero_walk[g->direction*4+g->walk]);
        sprite(g->x,g->y,id,0);
    }
    if(g->net_mode && g->peer_room==g->room && (!(g->peer_pose&128)||(g->peer_pose&64))) {
        uint8_t d=g->peer_pose&3,w=(g->peer_pose>>2)&3;
        uint8_t id=g->peer_attack?pgm_read_byte(&hero_attack[d][24-g->peer_attack]):pgm_read_byte(&hero_walk[d*4+w]);
        sprite(g->peer_x,g->peer_y,id,1);
    }
    /* Hostile shots receive tiles before distant enemies. */
    for(i=0;i<4;i++)if(g->projectiles[i].life) {
        const Projectile *p=&g->projectiles[i];
        sprite(p->x,p->y,pgm_read_byte(&projectile_poses[p->kind][p->kind>=3?0:p->direction][p->kind==4?0:((((p->kind>=3?96:128)-p->life)/(p->kind>=2?3:5))&3)]),0);
    }
    for(i=0;i<GAME_ENEMIES;i++) {
        uint8_t j,chosen=0;uint16_t nearest=65535;
        const Enemy *e;
        /* A distant actor must not consume tiles work.needed to see an attacker
         * next to the player. Overlapping actors share destination tiles. */
        for(j=0;j<GAME_ENEMIES;j++) if(!(drawn&(1<<j))) {
            int16_t x=g->enemies[j].x-g->x,y=g->enemies[j].y-g->y;
            uint16_t distance=(x<0?-x:x)+(y<0?-y:y);
            if(distance<nearest) { nearest=distance;chosen=j; }
        }
        drawn|=1<<chosen;e=&g->enemies[chosen];
        if(e->hp&&e->kind==51&&(g->enemy_state[chosen]&7)==ENEMY_HIDDEN)continue;
        if(e->hp&&e->kind==46&&g->enemy_state[chosen]!=ENEMY_WINDUP&&g->enemy_state[chosen]!=ENEMY_RECOVER&&g->enemy_state[chosen]!=ENEMY_RISE&&g->enemy_state[chosen]!=ENEMY_SINK)continue;
        if(e->hp&&g->enemy_state[chosen]==ENEMY_APPEAR){
#ifdef GAW_DUNGEON_COMBAT
            if(e->kind==67||e->kind==71||e->kind==95)sprite(e->x,e->y,pgm_read_byte(appear_poses+(30-e->decision)/10),0);
            else
#endif
            sprite(e->x,e->y,pgm_read_byte(appear_poses+((GAME_APPEAR_FRAMES-e->decision)>>4)),0);
        } else if(!e->hp&&g->enemy_state[chosen]==ENEMY_DYING){
            sprite(e->x,e->y,pgm_read_byte(death_poses+((GAME_DEATH_FRAMES-e->decision)>>2)),0);
        } else if(e->hp&&!(e->stun&2)) {
#ifdef GAW_DUNGEON_COMBAT
            if(e->kind==67){sprite(e->x,e->y,pgm_read_byte(&dungeon_guard_poses[e->direction][e->drop?0:(g->tick/10)&1]),0);continue;}
            if(e->kind==95){
                const uint8_t *poses=(g->enemy_state[chosen]&15)==ENEMY_RECOVER?dungeon_bizarrian_attack[e->direction]:dungeon_bizarrian_walk[e->direction];
                uint8_t frame=(g->enemy_state[chosen]&15)==ENEMY_RECOVER?(33-e->decision)/11:e->drop?0:(g->tick/16)&1;
                sprite(e->x,e->y,pgm_read_byte(poses+frame),0);continue;
            }
            if(e->kind==71){
                uint8_t phase=g->enemy_state[chosen]&15,rate=phase==ENEMY_WINDUP?4+(96-e->decision)/16:4;
                sprite(e->x,e->y,pgm_read_byte(&dungeon_bat_poses[e->direction][e->drop||phase==ENEMY_RECOVER?0:(g->tick/rate)&1]),0);continue;
            }
#endif
            uint8_t kind=e->kind==32?0:e->kind==38?1:e->kind==33?2:e->kind==39?3:e->kind==41?4:e->kind==42?5:e->kind==43?7:e->kind==44?8:e->kind==46?9:GAME_FLY(e->kind)?10:6;
            const uint8_t *poses=kind==10?(e->kind==35?moth_poses[e->direction]:fly_poses[e->direction]):kind==9?turret_poses[0]:kind==8&&g->enemy_state[chosen]==ENEMY_RECOVER?skeleton_rest_poses:kind==6&&(g->enemy_state[chosen]&7)==ENEMY_CHARGE?leaf_charge_poses:kind==7&&g->enemy_state[chosen]>=ENEMY_WINDUP?burn_poses:enemy_poses[kind];
            if(e->kind==58&&g->enemy_state[chosen]==ENEMY_LEAF_START)poses=leaf_start_poses;
            uint8_t frames=pgm_read_byte(poses);
            uint8_t frame=e->drop?0:(g->tick/(kind>=4?10:12))%frames;
            if(e->kind==58&&g->enemy_state[chosen]==ENEMY_LEAF_START)frame=((GAME_LEAF_START_FRAMES-e->decision+1)/6)%frames;
            if(kind==10)frame=g->enemy_state[chosen]/5;
            if(kind==9){
                uint8_t state=g->enemy_state[chosen],shadow=state==ENEMY_RISE||state==ENEMY_SINK;
                poses=turret_poses[shadow?0:state==ENEMY_WINDUP?1:2];frames=pgm_read_byte(poses);
                frame=((shadow?32:48)-e->decision)/(shadow?8:12);
                if(shadow)frame%=frames;else if(frame>=frames)frame=frames-1;
            }
            if(e->kind==51){
                uint8_t state=g->enemy_state[chosen]&7;
                poses=leap_poses[state==ENEMY_RISE?0:state==ENEMY_CHARGE?1:2];frames=pgm_read_byte(poses);
                frame=state==ENEMY_CHARGE?(33-e->decision)/24:(state==ENEMY_RISE?27-e->decision:40-e->decision)/13;
                if(frame>=frames)frame=frames-1;
            }
            sprite(e->x,e->y,pgm_read_byte(poses+1+frame),0);
        } else if(!e->hp&&e->drop&&(!e->stun&&e->decision<=120?(g->tick&4)==0:1)) {
            sprite(e->x,e->y,pgm_read_byte(loot_poses+e->drop-LOOT_HORN),0);
        }
    }
    text(1,20,UI_LIFE);number(5,20,g->health);
    text(9,20,UI_MP);number(11,20,g->mana);
    text(16,20,UI_HORNS);number(22,20,g->coins);
    for(i=0;i<8;i++) {
        int16_t fill=(uint16_t)g->health*64/24-i*8;
        tile(1+i,21,pgm_read_byte(&life_tiles[fill<0?0:fill>8?8:fill]));
    }
    text(10,21,UI_KEY);number(13,21,g->keys);
    text(17,21,UI_FEATHER);number(24,21,g->feather);
#ifdef GAW_DUNGEON_PREVIEW
    preview_text(1,22,PSTR("B PREV"));preview_text(9,22,PSTR("SELECT NEXT"));
#else
    text(1,22,UI_B_ITEMS);text(10,22,UI_OIL);number(14,22,g->oil);
#endif
    for(i=20;i<27;i++)tile(i,22,pgm_read_byte(font_tiles));
    if(g->net_mode)text(20,22,UI_LINK);
    for(i=0;i<12;i++)tile(27+i%4,20+i/4,pgm_read_byte(hud_weapon+i));
    if(!g->health&&!g->death_timer) {text(11,9,UI_GAME_OVER);text(9,11,UI_START_TO_RETRY);}
    else if(g->paused) {text(13,9,UI_PAUSED);
#ifdef GAW_DUNGEON_PREVIEW
        preview_text(7,10,PSTR("B PREV  SELECT NEXT"));
#else
        text(8,10,UI_SELECT_TITLE_MENU);
#endif
        text(9,11,UI_START_TO_PLAY);}
    if(g->dialog) {
        for(i=13*32;i<20*32;i++)vram[i]=pgm_read_byte(&font_tiles[0])-active_base+GAME_RAM_TILES;
        if(g->dialog==TALK_SHOP||g->dialog==TALK_ITEMS) {
            uint8_t shop=g->dialog==TALK_SHOP;
            text(2,13,shop?UI_SHOP:UI_INVENTORY);
            for(uint8_t row=0;row<(shop?3:4);row++){
                uint8_t item=shop?game_shop_item(g->room,row):row;
                text(4,14+row,item==0?UI_KEY:item==1?UI_MAGIC_FEATHER:item==2?UI_MAGIC_OIL:UI_GOLDEN_APPLE);
                number(23,14+row,shop?game_shop_price(g->room,item):item==0?g->keys:item==1?g->feather:item==2?g->oil:g->apple);
            }
            text(2,14+g->menu,UI_CURSOR);
            text(2,18,shop?UI_UP_DOWN_A_BUY:UI_UP_DOWN_A_USE);
            text(2,19,UI_B_OR_START_CLOSE);
        } else {
            text(2,14,dialog_text(g->dialog));
            text(2,19,g->dialog==TALK_INN||g->dialog==TALK_PAID_INN||g->dialog==TALK_APPLE||g->dialog==TALK_SAVE||g->dialog==TALK_NEW_GAME||g->dialog==TALK_TITLE||g->dialog==TALK_FEATHER?UI_A_YES_START_CANCEL:UI_A_CONTINUE);
        }
    } else if(GAME_INTERIOR(g->room))text(20,22,UI_A_TALK);
}
void game_render(Game *g){
#ifdef GAW_DUNGEON_COMBAT
    dungeon_geometry_sync(g);
#endif
#ifdef __AVR__
    SetRenderingParameters(FIRST_RENDER_LINE,g->title?192:184);
    uint8_t dac=DDRC;
    /* The SD sector buffer borrows compositor tiles. Keep the DAC blank
     * until the entire new room has been composed, including on a retry. */
    if(!g->title&&old_room!=g->room)DDRC=0;
#endif
    render(g);
#ifdef __AVR__
    DDRC=dac;
#endif
}
#ifndef __AVR__
uint8_t game_video_pixel(uint16_t x,uint16_t y) {
    uint8_t t=vram[(y>>3)*32+(x>>3)];uint8_t p=(y&7)*8+(x&7);
    return t<GAME_RAM_TILES?ram_tiles[t*64+p]:world_tiles[active_base+t-GAME_RAM_TILES][p];
}
#endif
