#include "radio_wallclock.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    ur_wallclock_t c={0};
    uint8_t p[10]={'C',0,0,0,0,0x58,0x02,23,59,59}; /* UTC+10 */
    assert(sizeof(c)==8);
    assert(ur_wallclock_accept(&c,p,10,250));
    assert(c.offset==600);
    assert(!ur_wallclock_tick(&c,24)); /* counter wrap, half second */
    assert(ur_wallclock_tick(&c,54)==1 && c.hour==0 && c.minute==0 && c.second==0);
    for(unsigned i=1;i<30;++i)ur_wallclock_tick(&c,(uint8_t)(54+i*60));
    assert(c.age==30);
    c.age=29;c.subframe=0;
    assert(ur_wallclock_tick(&c,(uint8_t)(c.frame+180))==3 && c.age==32);
    c.age=89;
    ur_wallclock_tick(&c,(uint8_t)(c.frame+60));
    assert(c.hour==255);
    for(unsigned i=0;i<200;++i)ur_wallclock_tick(&c,(uint8_t)(c.frame+60));
    assert(c.hour==255); /* age wrap must not make stale time valid */
    p[5]=0xd4;p[6]=0xfe;p[7]=12; /* UTC-05:00 */
    assert(ur_wallclock_accept(&c,p,10,0) && c.offset==-300 && c.age==0);
    p[7]=24;assert(!ur_wallclock_accept(&c,p,10,0));p[7]=12;
    p[5]=0xff;p[6]=0x7f;assert(!ur_wallclock_accept(&c,p,10,0));
    assert(!ur_wallclock_accept(&c,p,9,0));
    puts("PASS: clock midnight, frame wrap, resync cadence, stale timeout, offsets and malformed packets");
}
