/* GPL-3.0-or-later. No pad synthesis, animation data or random adaptation. */
#include "cpu_rapid.h"
void umk3_cpu_rapid_begin(Umk3CpuRapid *p,uint8_t low){
    p->phase=UMK3_RAPID_START;p->remaining=7;p->variant=low&1;p->age=0;
}
uint8_t umk3_cpu_rapid_wake(Umk3CpuRapid *p){
    ++p->age;
    if(p->phase==UMK3_RAPID_PAUSE&&p->age==2){
        p->phase=UMK3_RAPID_START;p->age=0;
        p->variant=(p->variant&1)|(p->variant&2?4:2);
    }
    return p->phase==UMK3_RAPID_RETRACT&&p->age>=(p->variant&2?3:6);
}
void umk3_cpu_rapid_contact(Umk3CpuRapid *p,uint8_t contact){
    p->phase=contact&&--p->remaining?UMK3_RAPID_PAUSE:UMK3_RAPID_RETRACT;
    p->age=0;
}
uint8_t umk3_cpu_rapid_frame(const Umk3CpuRapid *p){
    uint8_t age=p->age;
    if(p->phase==UMK3_RAPID_RETRACT){
        uint8_t length=p->variant&2?3:6;
        if(age>=length)age=length-1;
        return 14+(age/3)*2;
    }
    return p->phase==UMK3_RAPID_PAUSE||age>=9?8:age;
}
