#include "../uzenet-radio-wallclock.h"
#include "../../uzenet-common/uzenet-preferences.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static void zone(const char *root,const char *name){
    uzenet_preference_pair_t p={"account.timezone",name};
    assert(!uzenet_preferences_set_many(root,42,&p,1));
}
static int offset(uint8_t p[10]){return (int16_t)((uint16_t)p[5]|(uint16_t)p[6]<<8);}
int main(void){
    char root[]="/tmp/radio-timezone-XXXXXX";assert(mkdtemp(root));
    uint8_t p[10];
    ur_wallclock_packet(root,42,0,p);
    assert(p[0]=='C' && !offset(p) && !p[7] && !p[8] && !p[9]);
    zone(root,"America/Chicago");
    ur_wallclock_packet(root,42,1772956799,p); /* 2026-03-08 07:59:59 UTC */
    assert(offset(p)==-360 && p[7]==1 && p[8]==59 && p[9]==59);
    ur_wallclock_packet(root,42,1772956800,p);
    assert(offset(p)==-300 && p[7]==3 && !p[8] && !p[9]);
    zone(root,"Asia/Kathmandu");ur_wallclock_packet(root,42,1780272000,p);
    assert(offset(p)==345 && p[7]==5 && p[8]==45);
    zone(root,"Pacific/Kiritimati");ur_wallclock_packet(root,42,1780272000,p);
    assert(offset(p)==840 && p[7]==14);
    ur_wallclock_packet(root,43,1780272000,p);assert(!offset(p));
    zone(root,"Invalid/Zone");ur_wallclock_packet(root,42,1780272000,p);assert(!offset(p));
    char file[256];snprintf(file,sizeof(file),"%s/00042.prefs",root);unlink(file);
    snprintf(file,sizeof(file),"%s/.00042.lock",root);unlink(file);
    snprintf(file,sizeof(file),"%s/.00043.lock",root);unlink(file);rmdir(root);
    puts("PASS: UTC default, independent users, live timezone change, DST jump and fractional offsets");
}
