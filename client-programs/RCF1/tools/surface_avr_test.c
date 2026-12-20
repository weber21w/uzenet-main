#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "car_physics.h"
#include "rcp_physics_layout.h"
#include "assets/track_surface.h"
_Static_assert(offsetof(RcpCar,map_ox)==RCP_CAR_MAP_OX &&
               offsetof(RcpCar,map_oy)==RCP_CAR_MAP_OY &&
               offsetof(RcpCar,map_cache)==RCP_CAR_MAP_CACHE &&
               sizeof(RcpCar)==RCP_CAR_BYTES,"car ABI");
const RcpCar *rcp_surface_car;
uint8_t RcpReferenceSurface(uint16_t x,uint16_t y);
uint8_t RcpCheckBuilderAbi(void (*fn)(void));
volatile uint8_t test_passed,test_failure;
volatile uint32_t test_case,cache_cases,miss_cases,wall_cases;
volatile uint32_t cache_c_cycles,cache_asm_cycles,miss_c_cycles,miss_asm_cycles,wall_c_cycles,wall_asm_cycles;
volatile uint16_t cache_c_max,cache_asm_max,miss_c_max,miss_asm_max,wall_c_max,wall_asm_max;
static uint8_t arena[320],before[320],fallback_tid;
static volatile uint8_t read_count,read_tx,read_ty,actual;
static uint16_t probe_x,probe_y;
/* Host-side test reader: record the request and deliberately overwrite
 * call-clobbered registers, including those holding the quadrant bits. */
__attribute__((noinline)) uint8_t RcpMapReadU8(uint8_t x,uint8_t y){
    read_tx=x;read_ty=y;read_count++;
    __asm__ __volatile__("ldi r18,0xa5\nldi r19,0x5a\nldi r20,0xa5\nldi r21,0x5a\n"
        "ldi r22,0xa5\nldi r23,0x5a\nldi r26,0xa5\nldi r27,0x5a\nldi r30,0xa5\nldi r31,0x5a"
        :::"r18","r19","r20","r21","r22","r23","r26","r27","r30","r31");
    return fallback_tid;
}
static __attribute__((noinline)) void surface_c(void){actual=RcpReferenceSurface(probe_x,probe_y);}
static __attribute__((noinline)) void surface_asm(void){actual=RcpTrackSurface(probe_x,probe_y);}
static __attribute__((noinline)) uint16_t measure(void (*fn)(void)){TCNT1=0;fn();return TCNT1;}
__attribute__((noinline)) void test_done(void){for(;;)__asm__ __volatile__("nop");}
static uint8_t check(uint16_t x,uint16_t y){
    probe_x=x;probe_y=y;
    uint8_t tx=x>>3,ty=y>>3,kind,tid=0,expected;
    uint8_t dx=tx-rcp_surface_car->map_ox,dy=ty-rcp_surface_car->map_oy;
    if(x>=1024u||y>=1024u){kind=2;expected=4;}
    else{
        kind=(dx>=4u||dy>=4u);
        tid=kind?fallback_tid:rcp_surface_car->map_cache[dx*4u+dy];
        uint8_t raw=pgm_read_byte(rcproam_track_surface+(uint16_t)tid*2u+((y>>2)&1u));
        expected=(x&4u)?raw>>4:raw&15u;
    }
    uint16_t elapsed[2];
    for(uint8_t impl=0;impl<2;impl++){
        read_count=0;read_tx=read_ty=255;
        elapsed[impl]=measure(impl?surface_asm:surface_c);
        if(actual!=expected){test_failure=1+impl;return 0;}
        if(read_count!=(kind==1) || (kind==1 && (read_tx!=tx||read_ty!=ty))){test_failure=3+impl;return 0;}
    }
    if(!kind){cache_cases++;cache_c_cycles+=elapsed[0];cache_asm_cycles+=elapsed[1];
        if(elapsed[0]>cache_c_max)cache_c_max=elapsed[0];if(elapsed[1]>cache_asm_max)cache_asm_max=elapsed[1];}
    else if(kind==1){miss_cases++;miss_c_cycles+=elapsed[0];miss_asm_cycles+=elapsed[1];
        if(elapsed[0]>miss_c_max)miss_c_max=elapsed[0];if(elapsed[1]>miss_asm_max)miss_asm_max=elapsed[1];}
    else{wall_cases++;wall_c_cycles+=elapsed[0];wall_asm_cycles+=elapsed[1];
        if(elapsed[0]>wall_c_max)wall_c_max=elapsed[0];if(elapsed[1]>wall_asm_max)wall_asm_max=elapsed[1];}
    test_case++;return 1;
}
static const uint16_t edges[] PROGMEM={0,7,8,31,255,256,511,512,767,768,1023,1024,1025,2048,32767,32768,65535};
int main(void){
    cli();TCCR1A=0;TCCR1B=_BV(CS10);
    for(uint8_t placement=0;placement<4;placement++){
        memset(arena,0xa5,sizeof arena);
        RcpCar *car=(void*)(arena+(uint16_t)placement*67u+1u);
        rcp_surface_car=car;
        car->map_ox=placement==3?124u:placement*32u;
        car->map_oy=placement==3?124u:placement*27u;
        for(uint8_t tid=0;tid<196u;tid++){
            fallback_tid=tid;
            for(uint8_t cell=0;cell<16u;cell++)car->map_cache[cell]=(tid+cell)%196u;
            memcpy(before,arena,sizeof arena);
            for(uint8_t cell=0;cell<16u;cell++)for(uint8_t quad=0;quad<4;quad++)
                if(!check(((uint16_t)car->map_ox+(cell>>2))*8u+((quad&1u)?7u:0u),
                          ((uint16_t)car->map_oy+(cell&3u))*8u+((quad&2u)?7u:0u)))goto done;
            /* Miss on each side of the window, including unsigned underflow. */
            if(!check((uint16_t)(car->map_ox-1u)*8u+4u,(uint16_t)car->map_oy*8u+4u) ||
               !check((uint16_t)(car->map_ox+4u)*8u,(uint16_t)car->map_oy*8u) ||
               !check((uint16_t)car->map_ox*8u,(uint16_t)(car->map_oy-1u)*8u+4u) ||
               !check((uint16_t)car->map_ox*8u+4u,(uint16_t)(car->map_oy+4u)*8u+4u))goto done;
            if(memcmp(arena,before,sizeof arena)||rcp_surface_car!=car){test_failure=5;goto done;}
        }
        /* Every tile coordinate, alternating both nibble selections. */
        for(uint8_t tx=0;tx<128u;tx++)for(uint8_t ty=0;ty<128u;ty++)
            if(!check((uint16_t)tx*8u+((ty&1u)?4u:0u),(uint16_t)ty*8u+((tx&1u)?4u:0u)))goto done;
        for(uint8_t x=0;x<17u;x++)for(uint8_t y=0;y<17u;y++)
            if(!check(pgm_read_word(edges+x),pgm_read_word(edges+y)))goto done;
        probe_x=(uint16_t)car->map_ox*8u;probe_y=(uint16_t)car->map_oy*8u;
        if(!RcpCheckBuilderAbi(surface_asm)){test_failure=6;goto done;}
        probe_x=512;probe_y=0;
        if(!RcpCheckBuilderAbi(surface_asm)){test_failure=7;goto done;}
        probe_x=65535;
        if(!RcpCheckBuilderAbi(surface_asm)){test_failure=8;goto done;}
        if(memcmp(arena,before,sizeof arena)||rcp_surface_car!=car){test_failure=9;goto done;}
    }
    test_passed=1;
done:test_done();
}
