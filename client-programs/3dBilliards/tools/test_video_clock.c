#include <assert.h>
#include <stdint.h>
#include <stdio.h>
/* Model successive kernel getter results, including an interrupt between
 * its low/high loads. No host Uzebox runtime is needed by this fixture. */
#define UZEBOX_H
typedef uint16_t u16;
static const u16 *samples;
static unsigned cursor,limit;
static u16 GetVsyncCounter(void){assert(cursor<limit);return samples[cursor++];}
#include "../pool_clock.h"
static void check(const u16 *values,unsigned count,u16 expected){
    samples=values;cursor=0;limit=count;
    assert(Pool_VideoClock()==expected);assert(cursor==count);
}
int main(void){
    const u16 stable[]={0x2345,0x2345};
    const u16 normal_rollover[]={0x00ff,0x0100,0x0100,0x0100};
    const u16 torn_rollover[]={0x01ff,0x0100,0x0100,0x0100};
    const u16 counter_wrap[]={0xffff,0,0,0};
    const u16 torn_wrap[]={0x00ff,0,0,0};
    check(stable,2,0x2345);check(normal_rollover,4,0x0100);
    check(torn_rollover,4,0x0100);check(counter_wrap,4,0);check(torn_wrap,4,0);
    puts("Video clock: stable, byte rollover, torn ISR reads and full counter wrap: PASS");
}
