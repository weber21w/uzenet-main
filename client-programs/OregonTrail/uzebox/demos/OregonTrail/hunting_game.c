/*
 * Oregon Trail hunting minigame -- recovered-engine-informed Uzebox port.
 *
 * Pass 43 replaces the invented hunter/animal art, animal count, class table,
 * scoring and most input semantics from Pass 42 with data/code recovered from
 * the original language-card image whose public entry point is $E003.
 *
 * Remaining A027: input-timer seed clock and exact variable CPU cadence.
 * Original regional scenery, player collision resolver, gradual turns, walking
 * clocks, projectile and actor logic are checked against the recovered code.
 */
#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include <keyboard.h>
#include <spiram.h>
#include "videoModeApple2/videoMode.h"
#include "hunting_game.h"
#include "hunt_random.h"
#include "hunt_field.h"
#include "hunt_projectile.h"
#include "hunt_hunter.h"
#include "resource_cache.h"
#include "data/generated/sd/runtime_cache.inc"
#include "data/generated/runtime/runtime_blob.inc"

#define HUNT_BG_BANK          0u
#define HUNT_BG_ADDR          0x2000u
#define HUNT_ANIMAL_SLOTS     2u       /* exact: E0FF CMP #$02 */
#define HUNT_ENGINE_TICKS     2500u    /* exact: $EDF4:$EDF3 = $09C4 */
#define HUNT_DISPLAY_FIELDS   1464u    /* A027: calibrated original idle-hunt duration */
#define HUNT_MAX_KILLS        4u       /* exact: E153 CPY #$04 */
#define HUNT_W                ((int16_t)A2HGR_WIDTH)
#define HUNT_H                ((int16_t)A2HGR_HEIGHT)

/* Exact direction order used by $E005/$E015 and the expert-key table:
 * E, NE, N, NW, W, SW, S, SE. */
typedef struct __attribute__((packed)) HuntAnimal {
    int16_t x,y;
    int16_t dx,dy;
    uint8_t species;
    uint8_t frame;
    uint8_t active;
    uint8_t move_countdown;
    uint8_t move_period;
    uint8_t retry_countdown;
    uint8_t flip;
} HuntAnimal;

static HuntAnimal animals[HUNT_ANIMAL_SLOTS];
static OregonHuntField hunt_field;
static HuntAnimal corpses[6]; /* Original six corpse slots; spawn stops after4. */
static OregonHuntProjectile projectile;
static uint8_t hunt_aim,hunt_walk_phase,hunt_kills;
static OregonHuntHunter hunter={.period=1};
static uint8_t rowbuf[12];
static uint8_t spritebuf[HUNT_ORIG_HUNTER_FRAME_BYTES];

/* Small behavior tables recovered from the original LC engine.  The large
 * pixel banks are resident in UZEBLOB.BIN instead of AVR flash. */
static const uint8_t hunt_orig_delay_base[HUNT_ORIG_SPECIES] PROGMEM={3u,3u,11u,3u,3u,3u};
static const uint8_t hunt_orig_delay_rand[HUNT_ORIG_SPECIES] PROGMEM={4u,8u,4u,4u,4u,4u};
static const uint16_t hunt_orig_meat_base[HUNT_ORIG_SPECIES] PROGMEM={100u,200u,1700u,120u,2u,3u};
static const uint16_t hunt_orig_meat_rand[HUNT_ORIG_SPECIES] PROGMEM={40u,200u,300u,30u,8u,4u};
static const uint8_t hunt_orig_animal_w[HUNT_ORIG_SPECIES] PROGMEM={28u,28u,28u,28u,21u,21u};
static const uint8_t hunt_orig_animal_h[HUNT_ORIG_SPECIES] PROGMEM={20u,14u,17u,18u,10u,8u};
static const uint8_t hunt_orig_animal_stride[HUNT_ORIG_SPECIES] PROGMEM={4u,4u,4u,4u,3u,3u};
static const uint8_t hunt_orig_hunter_base[8] PROGMEM={7u,4u,1u,4u,7u,10u,13u,10u};
static const uint8_t hunt_orig_hunter_flip[8] PROGMEM={1u,1u,0u,0u,0u,0u,0u,1u};
static const uint8_t hunt_orig_walk_frame_offset[4] PROGMEM={0u,1u,0u,2u};
static const uint8_t hunt_orig_expert_keys[8] PROGMEM={';','P','O','I','K',',','.','/'};

static uint8_t hunt_live_updates;
/* The active raster owns SPI inside the timer ISR. Each live transaction
 * finishes before the next HSYNC interrupt (18 clocks/byte plus setup and
 * a conservative call margin). Larger reads are split into32-byte chunks. */
static void hunt_spi_window(uint8_t bytes){
    if(hunt_live_updates)WaitHsyncSafe(200u+18u*bytes);
}
__attribute__((noinline,noclone))
static void hunt_ram_read(uint8_t bank,uint16_t address,void *dst,uint16_t len){
    while(len){uint8_t n=len>32u?32u:(uint8_t)len;hunt_spi_window(n);
        SpiRamReadInto(bank,address,dst,n);address+=n;dst=(uint8_t*)dst+n;len-=n;}
}
__attribute__((noinline,noclone))
static void hunt_ram_write(uint8_t bank,uint16_t address,const void *src,uint16_t len){
    while(len){uint8_t n=len>32u?32u:(uint8_t)len;hunt_spi_window(n);
        SpiRamWriteFrom(bank,address,src,n);address+=n;src=(const uint8_t*)src+n;len-=n;}
}
__attribute__((noinline,noclone))
static void hunt_blob_read(uint16_t rel,void *dst,uint16_t len){
    while(len){uint8_t n=len>32u?32u:(uint8_t)len;hunt_spi_window(n);
        OregonCacheRead(OTCACHE_UZEBLOB_OFFSET+rel,dst,n);rel+=n;dst=(uint8_t*)dst+n;len-=n;}
}
static uint16_t hunt_fields(void){
    uint16_t a,b;do{a=GetVsyncCounter();b=GetVsyncCounter();}while(a!=b);return a;
}

/* LC RNG is exact. A027/A014: the initial timer uses the Uzebox input clock;
 * original keyboard-loop cycle timing remains a platform timing difference. */
static uint16_t hunt_rand_range(uint8_t *s,uint16_t limit){
    return OregonHuntRandomRange(s,limit);
}

static uint8_t orig_u8(const uint8_t *p,uint8_t i){ return pgm_read_byte(p+i); }
static uint16_t orig_u16(const uint16_t *p,uint8_t i){ return pgm_read_word(p+i); }
static uint8_t animal_w(uint8_t s){ return orig_u8(hunt_orig_animal_w,s); }
static uint8_t animal_h(uint8_t s){ return orig_u8(hunt_orig_animal_h,s); }
static uint8_t animal_stride(uint8_t s){ return orig_u8(hunt_orig_animal_stride,s); }

static void hunt_render_off(void){
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    WaitVsync(1);
}
static void hunt_render_on(void){
    A2HgrResumeRendering();
}

/* E2A7 uses aligned 42-pixel D430 sprites. Generated coordinates and all
 * phase bytes are original; both framebuffer and restore copy stay resident. */
__attribute__((noinline))
static void hunt_load_background(const OregonHuntField *field){
    uint8_t row[40]={0};uint8_t bank=A2HgrFramebufferBank();
    uint16_t fb=A2HgrFramebufferAddress();
    for(uint8_t y=0;y<A2HGR_HEIGHT;y++){
        uint16_t offset=(uint16_t)y*40u;
        hunt_ram_write(bank,fb+offset,row,40);
        hunt_ram_write(HUNT_BG_BANK,HUNT_BG_ADDR+offset,row,40);
    }
    for(uint8_t i=0;i<field->count;i++){
        const OregonHuntScenery *s=&field->scenery[i];
        uint16_t source=OTBLOB_HUNT_SCENERY_OFFSET+OregonHuntSceneryOffset(s->type);
        uint8_t height=OregonHuntSceneryHeight(s->type);
        uint16_t offset=(uint16_t)s->y*40u+s->x/7u;
        while(height--){
            hunt_blob_read(source,row,6);source+=6;
            hunt_ram_write(bank,fb+offset,row,6);
            hunt_ram_write(HUNT_BG_BANK,HUNT_BG_ADDR+offset,row,6);offset+=40;
        }
    }
}

static void restore_rect(int16_t x,int16_t y,uint8_t w,uint8_t h){
    if(x<0){ int16_t d=-x; if(d>=w) return; x=0; w=(uint8_t)(w-d); }
    if(y<0){ int16_t d=-y; if(d>=h) return; y=0; h=(uint8_t)(h-d); }
    if(x>=HUNT_W || y>=HUNT_H) return;
    if((int16_t)(x+w)>HUNT_W) w=(uint8_t)(HUNT_W-x);
    if((int16_t)(y+h)>HUNT_H) h=(uint8_t)(HUNT_H-y);
    uint8_t bx=(uint8_t)(x/7);
    uint8_t end=(uint8_t)(((uint16_t)x+w+6u)/7u);
    if(end>A2HGR_BYTES_PER_ROW) end=A2HGR_BYTES_PER_ROW;
    uint8_t span=(uint8_t)(end-bx);
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t fb=A2HgrFramebufferAddress();
    uint16_t off=(uint16_t)y*A2HGR_BYTES_PER_ROW+bx;
    while(h--){
        hunt_ram_read(HUNT_BG_BANK,(uint16_t)(HUNT_BG_ADDR+off),rowbuf,span);
        hunt_ram_write(bank,(uint16_t)(fb+off),rowbuf,span);
        off=(uint16_t)(off+A2HGR_BYTES_PER_ROW);
    }
}

/* Recovered HUNT sprites are Apple HGR row bytes: seven pixels per byte. */
static void draw_hgr_sprite(int16_t x,int16_t y,uint8_t w,uint8_t h,uint8_t stride,
                            const uint8_t *src,uint8_t flip,uint8_t save){
    int16_t left=x<0?0:x,top=y<0?0:y;
    int16_t right=x+w,bottom=y+h;
    if(right>HUNT_W)right=HUNT_W;
    if(bottom>HUNT_H)bottom=HUNT_H;
    if(left>=right || top>=bottom)return;
    uint8_t bx=(uint8_t)(left/7),span=(uint8_t)((right+6)/7-bx);
    uint8_t bank=A2HgrFramebufferBank();uint16_t fb=A2HgrFramebufferAddress();
    for(int16_t py=top;py<bottom;py++){
        uint16_t addr=fb+(uint16_t)py*A2HGR_BYTES_PER_ROW+bx;
        hunt_ram_read(bank,addr,rowbuf,span);
        for(int16_t px=left;px<right;px++){
            uint8_t sx=(uint8_t)(px-x),mx=flip?(uint8_t)(w-1u-sx):sx;
            uint8_t v=src[(uint16_t)(py-y)*stride+mx/7u];
            if(v&(uint8_t)(1u<<(mx%7u))){
                uint8_t q=(uint8_t)(px-bx*7u),mask=(uint8_t)(1u<<(q%7u));
                if(save&2u)rowbuf[q/7u]^=mask;else rowbuf[q/7u]|=mask;
            }
        }
        hunt_ram_write(bank,addr,rowbuf,span);
        if(save&1u)hunt_ram_write(HUNT_BG_BANK,HUNT_BG_ADDR+(uint16_t)py*40u+bx,rowbuf,span);
    }
}

static uint8_t eligible_species(uint8_t flag_mid,uint8_t flag_late,uint8_t flag_early,
                                uint8_t out[6]){
    /* $E56C leaves 3,4,5 as the permanent list and appends optional 0,1,2
     * according to argument bytes 2..4. */
    uint8_t n=0u;
    out[n++]=3u; out[n++]=4u; out[n++]=5u;
    if(flag_mid) out[n++]=0u;
    if(flag_late) out[n++]=1u;
    if(flag_early) out[n++]=2u;
    return n;
}

static void set_retry(HuntAnimal *a,uint8_t *rng){
    /* E16C-E176: random(7) OR 1 -> 1,3,5,7 engine ticks. */
    a->retry_countdown=(uint8_t)(((uint8_t)hunt_rand_range(rng,7u))|1u);
}

static uint8_t hunt_obstacle(const HuntAnimal *self,const OregonHuntBox *candidate,OregonHuntBox *obstacle,uint8_t kills){
    if(self?OregonHuntFieldCollision(&hunt_field,candidate,obstacle):OregonHuntSceneryCollision(&hunt_field,candidate,obstacle))return 1;
    for(uint8_t i=0;i<HUNT_ANIMAL_SLOTS+kills;i++){
        const HuntAnimal *other=i<HUNT_ANIMAL_SLOTS?&animals[i]:&corpses[i-HUNT_ANIMAL_SLOTS];
        if(other==self || !other->active)continue;
        obstacle->x=other->x;obstacle->y=other->y;
        obstacle->x2=other->x+animal_w(other->species)-1;obstacle->y2=other->y+animal_h(other->species)-1;
        if(candidate->x2>=obstacle->x && candidate->y2>=obstacle->y && obstacle->x2>=candidate->x && obstacle->y2>=candidate->y)return 1;
    }
    return 0;
}

static void try_spawn(HuntAnimal *a,uint8_t *rng,uint8_t kill_count,
                      uint8_t flag_mid,uint8_t flag_late,uint8_t flag_early,
                      uint8_t original_flag_one){
    if(kill_count>=HUNT_MAX_KILLS){ set_retry(a,rng); return; }

    /* E163 compares the high byte but E167's low-byte SBC overwrites carry.
     * With EDFC=0 this tests only the low byte: 0/1,256/257,512/513,768/769
     * all spawn. Preserve the original carry quirk, not an idealized 2/1000. */
    uint16_t threshold=original_flag_one?2u:4u;
    if((uint8_t)hunt_rand_range(rng,1000u)>=threshold){ set_retry(a,rng); return; }

    uint8_t list[6];
    uint8_t count=eligible_species(flag_mid,flag_late,flag_early,list);
    uint8_t species=list[(uint8_t)hunt_rand_range(rng,count)];
    uint8_t w=animal_w(species);
    /* E1A3-E1BA samples the movement period once, before side/position. */
    a->move_period=(uint8_t)(orig_u8(hunt_orig_delay_base,species)+
        hunt_rand_range(rng,(uint16_t)orig_u8(hunt_orig_delay_rand,species)+1u));
    a->species=species;
    for(;;){
    uint8_t from_left=(uint8_t)(hunt_rand_range(rng,100u)&1u);

    a->dx=from_left?4:-4;a->flip=!from_left; /* E1DD/E1FB */
    a->x=from_left?-(int16_t)w:HUNT_W;
    a->dy=(int8_t)((int16_t)hunt_rand_range(rng,5u)-2); /* E222-E235 */
    /* E239 retains Y from the signed-DY conversion: it indexes delay base
     * or delay range here, rather than the class height at offset seven. */
    uint8_t inset=a->dy<0?orig_u8(hunt_orig_delay_base,species):orig_u8(hunt_orig_delay_rand,species);
    a->y=(int16_t)hunt_rand_range(rng,(uint16_t)(HUNT_H-inset));
        OregonHuntBox box={a->x,a->y,a->x+w-1,a->y+animal_h(species)-1},other;
        if(!hunt_obstacle(a,&box,&other,kill_count))break;
    }
    /* The original shared countdown is zero after a successful spawn;
     * the next DEC wraps to 255 before the first movement. */
    a->move_countdown=0u;
    a->retry_countdown=0u;
    a->active=1u;
}

__attribute__((noinline))
static void animal_engine_tick(HuntAnimal *a,uint8_t *rng,uint8_t kill_count,
                               uint8_t flag_mid,uint8_t flag_late,uint8_t flag_early,
                               uint8_t original_flag_one){
    if(!a->active){
        if(--a->retry_countdown) return;
        try_spawn(a,rng,kill_count,flag_mid,flag_late,flag_early,original_flag_one);
        return;
    }
    if(--a->move_countdown) return;

    uint8_t species=a->species;
    a->move_countdown=a->move_period;
    a->frame=(uint8_t)((a->frame+1u)%3u); /* E7BD-E7C9 */
    int16_t original_dx=a->dx;
    uint8_t h=animal_h(species),w=animal_w(species);
    for(uint8_t attempt=0;attempt<3u;attempt++){
        OregonHuntBox candidate={a->x+a->dx,a->y+a->dy,a->x+a->dx+w-1,a->y+a->dy+h-1},obstacle;
        uint8_t blocked=hunt_obstacle(a,&candidate,&obstacle,kill_count);
        if(!blocked){
            if(candidate.x2<0 || candidate.x>=HUNT_W || candidate.y2<0 || candidate.y>=HUNT_H){a->active=0;a->retry_countdown=a->move_countdown;}
            else {a->x=candidate.x;a->y=candidate.y;}
            return;
        }
        if(attempt==2u){
            /* E82B increments only the complemented LOW byte; preserve its
             * negative-zero result (-256), then the explicit zero recovery. */
            a->flip=!(original_dx<0);
            a->dx=-(int16_t)original_dx;if(!(uint8_t)original_dx)a->dx-=256;
            if(!a->dx)a->dx=4;
            a->dy=(int16_t)hunt_rand_range(rng,5u)-2;return;
        }
        int8_t delta[4]={(int8_t)(obstacle.x-candidate.x2),(int8_t)(obstacle.y-candidate.y2),
            (int8_t)(obstacle.x2-candidate.x),(int8_t)(obstacle.y2-candidate.y)};
        uint8_t ax=delta[0]<0?-delta[0]:delta[0],bx=delta[2]<0?-delta[2]:delta[2];
        uint8_t ay=delta[1]<0?-delta[1]:delta[1],by=delta[3]<0?-delta[3]:delta[3];
        int16_t dx=a->dx+(ax<bx?delta[0]:delta[2]);
        if(((uint8_t)dx^(uint8_t)a->dx)&128u)a->flip^=1;
        a->dx=dx;a->dy+=ay<by?delta[1]:delta[3];
        uint8_t low=(uint8_t)a->dx;
        if((int8_t)low>=5)low=4;
        else if((int8_t)low<0 && low<=252u)low=252u;
        a->dx=(int16_t)(((uint16_t)a->dx&0xff00u)|low);
        low=(uint8_t)a->dy;
        if(a->dy>=0){if(low>=8u)low=7;}
        else if(low>249u)low=249u; /* E92D's BCS retains its original inverted clamp. */
        a->dy=(int16_t)(((uint16_t)a->dy&0xff00u)|low);
    }
}

static uint8_t direct_joy_aim(uint16_t now,uint8_t oldaim){
    /* Uzebox-only direct aiming convenience. Original keyboard direction order
     * is E,NE,N,NW,W,SW,S,SE. */
    uint8_t u=(now&BTN_UP)!=0u,d=(now&BTN_DOWN)!=0u,l=(now&BTN_LEFT)!=0u,r=(now&BTN_RIGHT)!=0u;
    if(u&&r) return 1u;
    if(u&&l) return 3u;
    if(d&&l) return 5u;
    if(d&&r) return 7u;
    if(r) return 0u;
    if(u) return 2u;
    if(l) return 4u;
    if(d) return 6u;
    return oldaim;
}

static uint16_t exact_class_raw_meat(uint8_t species,uint8_t *rng){
    uint16_t base=orig_u16(hunt_orig_meat_base,species);
    uint16_t range=orig_u16(hunt_orig_meat_rand,species);
    return (uint16_t)(base+hunt_rand_range(rng,(uint16_t)(range+1u)));
}

static uint8_t sprite_pixel(uint16_t source,int16_t left,int16_t top,uint8_t w,uint8_t h,uint8_t stride,uint8_t flip,int16_t x,int16_t y){
    if(x<left || y<top || x>=left+w || y>=top+h)return 0;
    uint8_t sx=(uint8_t)(x-left);if(flip)sx=w-1u-sx;
    uint8_t bits;hunt_blob_read(source+(uint16_t)(y-top)*stride+sx/7u,&bits,1);
    return (bits>>(sx%7u))&1u;
}
static uint8_t hunt_pixel(int16_t x,int16_t y){
    if(x<0 || y<0 || x>=HUNT_W || y>=HUNT_H)return 0;
    uint8_t bits;hunt_ram_read(HUNT_BG_BANK,HUNT_BG_ADDR+(uint16_t)y*40u+x/7u,&bits,1);
    if(bits&(1u<<(x%7u)))return 1;
    for(uint8_t i=0;i<HUNT_ANIMAL_SLOTS;i++)if(animals[i].active){
        const HuntAnimal *a=&animals[i];uint8_t kind=a->species;
        uint16_t source=OTBLOB_HUNT_ORIG_ANIMALS_OFFSET+((uint16_t)kind*3u+a->frame)*80u;
        if(sprite_pixel(source,a->x,a->y,animal_w(kind),animal_h(kind),animal_stride(kind),a->flip,x,y))return 1;
    }
    uint8_t frame=orig_u8(hunt_orig_hunter_base,hunt_aim)+orig_u8(hunt_orig_walk_frame_offset,hunt_walk_phase);
    return sprite_pixel(OTBLOB_HUNT_ORIG_HUNTER_OFFSET+(uint16_t)(frame-1u)*84u,
        hunt_field.hunter_x,hunt_field.hunter_y,21,28,3,orig_u8(hunt_orig_hunter_flip,hunt_aim),x,y);
}
__attribute__((noinline))
static void advance_projectile(OregonHuntResult *result,uint8_t *kills,uint8_t random[6]){
    if(!OregonHuntProjectileAdvance(&projectile,hunt_pixel))return;
    OregonHuntBox box={projectile.x,projectile.y,projectile.x+1,projectile.y+1};
    if(OregonHuntFieldCollision(&hunt_field,&box,0))return;
    for(uint8_t i=0;i<HUNT_ANIMAL_SLOTS;i++){
        HuntAnimal *a=&animals[i];uint8_t kind=a->species;
        if(!a->active || box.x2<a->x || box.y2<a->y || box.x>=a->x+animal_w(kind) || box.y>=a->y+animal_h(kind))continue;
        corpses[*kills]=*a;result->raw_meat_score+=exact_class_raw_meat(kind,random);
        uint8_t stride=animal_stride(kind),height=animal_h(kind);
        /* Original D430 dead frame shares its live class dimensions. */
        uint8_t dead[80];hunt_blob_read(OTBLOB_HUNT_SCENERY_OFFSET+OregonHuntCorpseOffset(kind),dead,(uint16_t)stride*height);
        draw_hgr_sprite(a->x,a->y,animal_w(kind),height,stride,dead,a->flip,1);
        a->active=0;a->retry_countdown=(uint8_t)(hunt_rand_range(random,4)|1u);(*kills)++;return;
    }
}

static void draw_animal(const HuntAnimal *a){
    if(!a->active) return;
    uint8_t s=a->species,w=animal_w(s),h=animal_h(s),stride=animal_stride(s);
    uint16_t frame_index=(uint16_t)s*HUNT_ORIG_ANIMAL_FRAMES+a->frame;
    uint16_t rel=(uint16_t)(OTBLOB_HUNT_ORIG_ANIMALS_OFFSET+frame_index*HUNT_ORIG_ANIMAL_FRAME_BYTES);
    hunt_blob_read(rel,spritebuf,HUNT_ORIG_ANIMAL_FRAME_BYTES);
    draw_hgr_sprite(a->x,a->y,w,h,stride,spritebuf,a->flip,0);
}

static void draw_hunter(int16_t hx,int16_t hy,uint8_t aim,uint8_t walk_phase){
    uint8_t base=pgm_read_byte(&hunt_orig_hunter_base[aim&7u]);
    uint8_t off=pgm_read_byte(&hunt_orig_walk_frame_offset[walk_phase&3u]);
    uint8_t id=(uint8_t)(base+off);
    uint8_t flip=pgm_read_byte(&hunt_orig_hunter_flip[aim&7u]);
    uint16_t rel=(uint16_t)(OTBLOB_HUNT_ORIG_HUNTER_OFFSET+(uint16_t)(id-1u)*HUNT_ORIG_HUNTER_FRAME_BYTES);
    hunt_blob_read(rel,spritebuf,HUNT_ORIG_HUNTER_FRAME_BYTES);
    draw_hgr_sprite(hx,hy,HUNT_ORIG_HUNTER_W,HUNT_ORIG_HUNTER_H,
                    HUNT_ORIG_HUNTER_STRIDE,spritebuf,flip,0);
}

static uint8_t hunter_blocked(const OregonHuntBox *box){
    OregonHuntBox obstacle;return hunt_obstacle(0,box,&obstacle,hunt_kills);
}
static uint8_t hunt_apple_key(uint8_t key){
    /* Uzebox returns the letter and modifier separately; LC EC29 expects 0x10. */
    if((key=='p' || key=='P') && (KeyboardGetModifiers()&KB_FLAG_CTRL))return 16;
    if(key==KB_LEFT)return 8;
    if(key==KB_RIGHT)return 21;
    if(key==KB_UP)return 11;
    if(key==KB_DOWN)return 10;
    return key;
}

__attribute__((noinline)) void OregonHuntRun(uint16_t bullets,
                   uint8_t original_flag_mid,
                   uint8_t original_flag_late,
                   uint8_t original_flag_early,
                   uint8_t original_flag_one,
                   uint8_t original_region,
                   uint8_t *rng_state,
                   OregonHuntResult *result){

    result->bullets_left=bullets;
    result->raw_meat_score=0u;
    result->aborted=0u;

    hunt_live_updates=0;hunt_render_off();
    OregonHuntFieldInitialize(&hunt_field,rng_state,original_region);
    hunt_load_background(&hunt_field);
    OregonHuntHunterInitialize(&hunter,&hunt_field);
    projectile.active=0;hunt_kills=0;
    for(uint8_t i=0u;i<HUNT_ANIMAL_SLOTS;i++){
        animals[i].active=0u;
        animals[i].retry_countdown=(uint8_t)(hunt_rand_range(rng_state,7u)|1u);
    }

    draw_hunter(hunter.x,hunter.y,hunter.aim,hunter.phase);
    hunt_render_on();

    uint16_t oldjoy=ReadJoypad(0),last_fields=hunt_fields(),elapsed_fields=0;
    uint32_t tick_accum=0u;uint8_t pending_key=0;hunt_live_updates=1;
    for(;;){
        WaitVsync(1); /* The HGR ISR publishes this at the END of active video. */
        uint16_t field_clock=hunt_fields(),fields=(uint16_t)(field_clock-last_fields);last_fields=field_clock;
        if(fields>HUNT_DISPLAY_FIELDS-elapsed_fields)fields=HUNT_DISPLAY_FIELDS-elapsed_fields;
        uint16_t now=ReadJoypad(0),edge=(uint16_t)(now&(uint16_t)~oldjoy); oldjoy=now;
        if(!pending_key && KeyboardHasKey())pending_key=hunt_apple_key(KeyboardGetKey(true));
        if(edge&BTN_A)pending_key=' ';
        if(edge&BTN_START)pending_key=13;
        if(edge&(BTN_B|BTN_SELECT)){result->aborted=1;break;}
        uint8_t joy_direction=direct_joy_aim(now,255);
        if(joy_direction!=255 && !pending_key)pending_key=pgm_read_byte(&hunt_orig_expert_keys[joy_direction]);
        /* The original control-P loop leaves the completed screen untouched. */
        if(hunter.paused && !pending_key)continue;

        /* Restore last dynamic sprites from the saved field. */
        if(projectile.active)restore_rect(projectile.x,projectile.y,2,2);
        restore_rect(hunter.x,hunter.y,HUNT_ORIG_HUNTER_W,HUNT_ORIG_HUNTER_H);
        for(uint8_t i=0u;i<HUNT_ANIMAL_SLOTS;i++) if(animals[i].active)
            restore_rect(animals[i].x,animals[i].y,animal_w(animals[i].species),animal_h(animals[i].species));

        /* Accumulate actual elapsed output fields, so an update that spans a
         * raster does not extend the hunting clock. Exact variable source CPU
         * cadence remains A027; logical2500 ticks and measured idle duration hold. */
        if(!hunter.paused){elapsed_fields+=fields;tick_accum+=(uint32_t)fields*HUNT_ENGINE_TICKS;}
        while(tick_accum>=HUNT_DISPLAY_FIELDS){
            tick_accum-=HUNT_DISPLAY_FIELDS;
            uint8_t key=0;
            if(hunter.poll_count==1 || hunter.paused){key=pending_key;pending_key=0;}
            int16_t shot_x=hunter.x;uint8_t shot_y=hunter.y,shot_aim=hunter.aim;
            uint8_t action=OregonHuntHunterTick(&hunter,key,hunter_blocked);
            if(action&HUNT_INPUT_ABORT){result->aborted=1;goto hunt_done;}
            if(hunter.paused){tick_accum+=HUNT_DISPLAY_FIELDS;break;}
            if((action&HUNT_INPUT_FIRE) && result->bullets_left && !projectile.active){
                result->bullets_left--;OregonHuntProjectileFire(&projectile,shot_x,shot_y,shot_aim);
            }
            hunt_field.hunter_x=hunter.x;hunt_field.hunter_y=hunter.y;
            hunt_aim=hunter.aim;hunt_walk_phase=hunter.phase;
            advance_projectile(result,&hunt_kills,rng_state);
            for(uint8_t i=0u;i<HUNT_ANIMAL_SLOTS;i++)
                animal_engine_tick(&animals[i],rng_state,hunt_kills,
                                   original_flag_mid,original_flag_late,original_flag_early,
                                   original_flag_one);
        }

        for(uint8_t i=0u;i<HUNT_ANIMAL_SLOTS;i++) draw_animal(&animals[i]);
        draw_hunter(hunter.x,hunter.y,hunter.aim,hunter.phase);
        if(projectile.active){uint8_t dot[2]={3,3};draw_hgr_sprite(projectile.x,projectile.y,2,2,1,dot,0,2);}
        if(elapsed_fields==HUNT_DISPLAY_FIELDS && !hunter.paused)break;
        /* E103-E114 expires all2500 ticks even with no ammunition. */
    }
hunt_done:
    hunt_live_updates=0;
}
