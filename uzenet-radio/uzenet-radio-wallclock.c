#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-wallclock.h"
#include "../uzenet-common/uzenet-preferences.h"
#include <unicode/ucal.h>
#include <string.h>

void ur_wallclock_packet(const char *root, uint16_t uid, time_t now, uint8_t out[10])
{
    UChar zone[128] = {'U','T','C',0};
    uzenet_preferences_t prefs;
    uzenet_preferences_init(&prefs);
    if(uzenet_preferences_load(root,uid,&prefs)==0){
        const char *name=uzenet_preferences_get(&prefs,"account.timezone");
        if(name && strlen(name)<128u){
            size_t i=0;
            for(;name[i];++i)zone[i]=(unsigned char)name[i];
            zone[i]=0;
        }
    }
    uzenet_preferences_free(&prefs);
    /* Per-call calendar: never mutate the process TZ in this multithreaded server. */
    UErrorCode error=U_ZERO_ERROR;
    UCalendar *calendar=ucal_open(zone,-1,"en_US_POSIX",UCAL_GREGORIAN,&error);
    int32_t offset=0;
    if(U_SUCCESS(error) && calendar){
        ucal_setMillis(calendar,(UDate)now*1000.0,&error);
        offset=ucal_get(calendar,UCAL_ZONE_OFFSET,&error)+ucal_get(calendar,UCAL_DST_OFFSET,&error);
    }
    if(calendar)ucal_close(calendar);
    if(U_FAILURE(error))offset=0;
    int16_t minutes=(int16_t)(offset/60000);
    time_t local=now+(time_t)minutes*60;
    struct tm parts;
    gmtime_r(&local,&parts);
    out[0]='C';
    for(unsigned i=0;i<4;++i)out[1+i]=(uint32_t)now>>(8*i);
    out[5]=(uint16_t)minutes;out[6]=(uint16_t)minutes>>8;
    out[7]=parts.tm_hour;out[8]=parts.tm_min;out[9]=parts.tm_sec;
}
