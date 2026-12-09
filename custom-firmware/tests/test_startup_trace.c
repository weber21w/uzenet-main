#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "un_startup_trace.h"
int main(void){
    UnStartupTrace t={0};int a,b,x,y;
    for(unsigned i=0;i<25;++i)un_startup_wifi(&t,i*100,3,205);
    assert(t.wifi_total==25 && t.wifi_count==16);
    for(unsigned i=0;i<16;++i)assert(t.wifi[(t.wifi_next+i)%16].ms==(i+9)*100);
    un_startup_attempt(&t,&a);un_startup_bind(&t,&b,&y);
    un_startup_step(&t,&y,9,0,10);un_startup_step(&t,&y,9,1,100);
    assert(!t.steps[9].calls); /* other TLS owner excluded */
    un_startup_bind(&t,&a,&x);
    un_startup_step(&t,&x,9,1,100);assert(!t.steps[9].calls);
    un_startup_step(&t,&x,9,0,UINT32_MAX-9);un_startup_step(&t,&x,9,1,10);
    assert(t.steps[9].calls==1 && t.steps[9].total_us==20 && t.steps[9].max_us==20);
    un_startup_step(&t,&x,9,0,100);un_startup_step(&t,&x,9,1,115);
    assert(t.steps[9].calls==2 && t.steps[9].total_us==35 && t.steps[9].max_us==20);
    un_startup_attempt(&t,&b);assert(!t.steps[9].calls && !t.ssl && t.wifi_total==25);
    un_startup_step(&t,&x,9,1,200);assert(!t.steps[9].calls);
    un_startup_bind(&t,&b,&y);un_startup_step(&t,&y,99,0,0);assert(!t.active);
    puts("PASS: bounded chronological Wi-Fi trace, TLS owner isolation, balanced steps, wrap and per-attempt reset without losing Wi-Fi history");
}
