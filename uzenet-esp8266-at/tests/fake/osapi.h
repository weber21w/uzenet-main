#ifndef OSAPI_H
#define OSAPI_H
#include <stdio.h>
#include <string.h>
#include "os_type.h"
#define os_memset memset
#define os_memcpy memcpy
#define os_strncpy strncpy
#define os_strlen strlen
#define os_sprintf sprintf
void os_timer_disarm(os_timer_t* t);
void os_timer_setfn(os_timer_t* t,void(*fn)(void*),void* a);
void os_timer_arm(os_timer_t* t,uint32 ms,int repeat);
#endif
