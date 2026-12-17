/*
 * Oregon Trail moving-sprite SPI-RAM stress test
 * ------------------------------------------------
 * This deliberately tests the architecture intended for hunting:
 *
 *   pristine static HGR background in SPI RAM
 *           +
 *   writable display HGR page in SPI RAM
 *           +
 *   several moving 1bpp white sprites
 *
 * Each frame first restores every old sprite rectangle from the pristine
 * background, moves all sprites, then OR-composites every new sprite into the
 * writable display page.  The display renderer itself remains completely
 * unchanged and still consumes only 40 SPI bytes per visible scanline.
 *
 * Sprite X is pixel-granular. Seven pre-shifted mask variants avoid runtime
 * bit shifting; movement therefore exercises all seven HGR byte alignments.
 */
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <spiram.h>
#include "videoModeApple2/videoMode.h"
#include "hunting_stress.h"
#include "data/generated/hunting/hunt_sprite.inc"

#define HUNT_WORK_BANK 0u
#define HUNT_WORK_ADDR 0x0000u
#define HUNT_BG_BANK   0u
#define HUNT_BG_ADDR   0x2000u

/* Set by the custom renderer at the end of every active field. Capturing the
 * FIELD bit around a sprite update tells us whether the next active field had
 * to interrupt the update. If that happens, the SPI update is too slow for a
 * safe 60 Hz game loop and the test latches the Uzebox LED on. */
extern volatile uint8_t sync_flags;

#ifndef SYNC_FLAG_FIELD
#define SYNC_FLAG_FIELD 0x02u
#endif

typedef struct {
    uint8_t x;
    uint8_t y;
    int8_t dx;
    int8_t dy;
} HuntStressSprite;

static HuntStressSprite hs[A2SPRITE_STRESS_COUNT];
static uint8_t rowbuf[HUNT_SPRITE_SPAN];
static uint8_t overrun_count;

static uint8_t sprite_span(uint8_t x){
    return pgm_read_byte(&hunt_sprite_span[x % 7u]);
}

static uint16_t row_addr(uint8_t x, uint8_t y){
    return (uint16_t)y * A2HGR_BYTES_PER_ROW + (uint16_t)(x / 7u);
}

static void restore_sprite(const HuntStressSprite *s){
    const uint8_t span=sprite_span(s->x);
    uint16_t off=row_addr(s->x,s->y);
    for(uint8_t sy=0;sy<HUNT_SPRITE_H;sy++){
        SpiRamReadInto(HUNT_BG_BANK,(uint16_t)(HUNT_BG_ADDR+off),rowbuf,span);
        SpiRamWriteFrom(HUNT_WORK_BANK,(uint16_t)(HUNT_WORK_ADDR+off),rowbuf,span);
        off += A2HGR_BYTES_PER_ROW;
    }
}

static void draw_sprite(const HuntStressSprite *s){
    const uint8_t shift=s->x % 7u;
    const uint8_t span=pgm_read_byte(&hunt_sprite_span[shift]);
    uint16_t off=row_addr(s->x,s->y);
    for(uint8_t sy=0;sy<HUNT_SPRITE_H;sy++){
        SpiRamReadInto(HUNT_WORK_BANK,(uint16_t)(HUNT_WORK_ADDR+off),rowbuf,span);
        for(uint8_t b=0;b<span;b++){
            rowbuf[b] |= pgm_read_byte(&hunt_sprite_or[shift][sy][b]);
        }
        SpiRamWriteFrom(HUNT_WORK_BANK,(uint16_t)(HUNT_WORK_ADDR+off),rowbuf,span);
        off += A2HGR_BYTES_PER_ROW;
    }
}

static void move_sprite(HuntStressSprite *s){
    int16_t nx=(int16_t)s->x+s->dx;
    int16_t ny=(int16_t)s->y+s->dy;
    const int16_t xmax=(int16_t)A2HGR_WIDTH-HUNT_SPRITE_W;
    const int16_t ymax=(int16_t)A2HGR_HEIGHT-HUNT_SPRITE_H;

    if(nx<0){ nx=0; s->dx=(int8_t)-s->dx; }
    else if(nx>xmax){ nx=xmax; s->dx=(int8_t)-s->dx; }
    if(ny<0){ ny=0; s->dy=(int8_t)-s->dy; }
    else if(ny>ymax){ ny=ymax; s->dy=(int8_t)-s->dy; }
    s->x=(uint8_t)nx;
    s->y=(uint8_t)ny;
}

void HuntingStressInit(void){
    static const uint8_t init_x[10]={8,48,88,128,168,208,28,108,188,228};
    static const uint8_t init_y[10]={14,34,54,74,94,114,132,26,62,146};
    static const int8_t init_dx[10]={1,1,-1,2,-2,1,-1,2,-1,-2};
    static const int8_t init_dy[10]={1,-1,1,-1,1,-1,1,1,-1,-1};

    overrun_count=0;
    for(uint8_t i=0;i<A2SPRITE_STRESS_COUNT;i++){
        hs[i].x=init_x[i];
        hs[i].y=init_y[i];
        hs[i].dx=init_dx[i];
        hs[i].dy=init_dy[i];
        draw_sprite(&hs[i]);
    }
    *debug_port1=A2SPRITE_STRESS_COUNT;
    *debug_port2=0;
    SetLedOff();
}

void HuntingStressFrame(void){
    const uint8_t start_field=sync_flags & SYNC_FLAG_FIELD;

    /* Erase every previous position before drawing any new position. This is
     * overlap-safe: all old sprites disappear first, then the new set is
     * composited in order with read/OR/write operations. */
    for(uint8_t i=0;i<A2SPRITE_STRESS_COUNT;i++) restore_sprite(&hs[i]);
    for(uint8_t i=0;i<A2SPRITE_STRESS_COUNT;i++) move_sprite(&hs[i]);
    for(uint8_t i=0;i<A2SPRITE_STRESS_COUNT;i++) draw_sprite(&hs[i]);

    if((sync_flags & SYNC_FLAG_FIELD) != start_field){
        if(overrun_count != 0xffu) overrun_count++;
        SetLedOn();
    }
    *debug_port1=A2SPRITE_STRESS_COUNT;
    *debug_port2=overrun_count;
}

uint8_t HuntingStressOverruns(void){ return overrun_count; }
