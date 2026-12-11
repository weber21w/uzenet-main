/* Build-time DoomWireframe map selector. Only the selected map header is linked. */
#ifndef DOOM_RUNTIME_MAP_SELECT_H
#define DOOM_RUNTIME_MAP_SELECT_H

#ifndef DOOM_MULTI_LEVEL
#define DOOM_MULTI_LEVEL 0
#endif
#if DOOM_MULTI_LEVEL
#include "doom_episode_map.h"
#else

#define DOOM_MAP_E1M1  1
#define DOOM_MAP_E1M3  2
#define DOOM_MAP_MAP01 3
#define DOOM_MAP_MAP07 4
#define DOOM_MAP_E1M2  5
#define DOOM_MAP_E3M8  6
#define DOOM_MAP_MAP32 7
#define DOOM_MAP_E1M4  8
#define DOOM_MAP_E1M5  9
#define DOOM_MAP_E1M6  10
#define DOOM_MAP_E1M8  11
#define DOOM_MAP_E1M7  12
#define DOOM_MAP_MAP08 13
#define DOOM_MAP_MAP02 14
#define DOOM_MAP_GDM01 15
#define DOOM_MAP_GDM03 16
#define DOOM_MAP_DW501 17
#define DOOM_MAP_DW502 18

#ifndef DOOM_MAP
#define DOOM_MAP DOOM_MAP_E1M1
#endif

#if DOOM_MAP == DOOM_MAP_E1M1
#if DOOM_EXTERNAL_MAP
#include "doom_map_external.h"
#else
#include "maps/doom_map_e1m1.h"
#endif
#elif DOOM_MAP == DOOM_MAP_E1M3
#include "maps/doom_map_e1m3.h"
#elif DOOM_MAP == DOOM_MAP_MAP01
#include "maps/doom_map_map01.h"
#elif DOOM_MAP == DOOM_MAP_MAP07
#include "maps/doom_map_map07.h"
#elif DOOM_MAP == DOOM_MAP_E1M2
#include "maps/doom_map_e1m2.h"
#elif DOOM_MAP == DOOM_MAP_E1M4
#include "maps/doom_map_e1m4.h"
#elif DOOM_MAP == DOOM_MAP_E1M5
#include "maps/doom_map_e1m5.h"
#elif DOOM_MAP == DOOM_MAP_E1M6
#include "maps/doom_map_e1m6.h"
#elif DOOM_MAP == DOOM_MAP_E1M8
#include "maps/doom_map_e1m8.h"
#elif DOOM_MAP == DOOM_MAP_E1M7
#include "maps/doom_map_e1m7.h"
#elif DOOM_MAP == DOOM_MAP_E3M8
#include "maps/doom_map_e3m8.h"
#elif DOOM_MAP == DOOM_MAP_MAP32
#include "maps/doom_map_map32.h"
#elif DOOM_MAP == DOOM_MAP_MAP08
#include "maps/doom_map_map08.h"
#elif DOOM_MAP == DOOM_MAP_MAP02
#include "maps/doom_map_map02.h"
#elif DOOM_MAP == DOOM_MAP_GDM01
#include "maps/doom_map_gdm01.h"
#elif DOOM_MAP == DOOM_MAP_GDM03
#include "maps/doom_map_gdm03.h"
#elif DOOM_MAP == DOOM_MAP_DW501
#include "maps/doom_map_dw501.h"
#elif DOOM_MAP == DOOM_MAP_DW502
#include "maps/doom_map_dw502.h"
#else
#error Invalid DOOM_MAP selection
#endif

#endif /* !DOOM_MULTI_LEVEL */

/* Older single-map headers predate the sphere pickup kinds. */
#ifndef DOOM_PICKUP_SOULSPHERE
#define DOOM_PICKUP_SOULSPHERE 16u
#define DOOM_PICKUP_MEGASPHERE 17u
#endif

#ifndef DOOM_DOOR_STORAGE_COUNT
#define DOOM_DOOR_STORAGE_COUNT ((DOOM_DOOR_COUNT) ? (DOOM_DOOR_COUNT) : 1u)
#endif
#ifndef DOOM_LIFT_STORAGE_COUNT
#define DOOM_LIFT_STORAGE_COUNT ((DOOM_LIFT_COUNT) ? (DOOM_LIFT_COUNT) : 1u)
#endif
#ifndef DOOM_PICKUP_STORAGE_COUNT
#define DOOM_PICKUP_STORAGE_COUNT ((DOOM_PICKUP_COUNT) ? (DOOM_PICKUP_COUNT) : 1u)
#endif

#endif
