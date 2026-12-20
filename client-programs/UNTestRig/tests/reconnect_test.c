#include "../reconnect.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 RigReconnect r={0};RigReconnectEnable(&r);
 RigReconnectResult(&r,65500,0);assert(r.next==264&&r.delay==600);
 assert(!RigReconnectDue(&r,263,0,0)&&RigReconnectDue(&r,264,0,0));
 assert(!RigReconnectDue(&r,264,1,0)&&!RigReconnectDue(&r,264,0,1));
 RigReconnectResult(&r,264,0);assert(r.next==864&&r.delay==1200);
 RigReconnectResult(&r,864,0);assert(r.next==2064&&r.delay==1800);
 RigReconnectResult(&r,2064,0);assert(r.next==3864&&r.delay==1800);
 RigReconnectResult(&r,3864,1);assert(r.delay==300);
 r.enabled=0;assert(!RigReconnectDue(&r,4500,0,0));
 RigReconnectEnable(&r);assert(r.enabled&&r.delay==300);
 puts("PASS: automatic reconnect backoff, wrap, success reset, busy gating and explicit stop");
}
