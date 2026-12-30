/* Build-time UzeDuke map selector. Only the selected map header is linked. */
#ifndef DOOM_RUNTIME_MAP_SELECT_H
#define DOOM_RUNTIME_MAP_SELECT_H

#define DOOM_MAP_E1M1  1
#define DOOM_MAP_E1M3  2
#define DOOM_MAP_MAP01 3
#define DOOM_MAP_MAP07 4
#define DOOM_MAP_E1M2  5
#define DOOM_MAP_E3M8  6
#define DOOM_MAP_MAP32 7
#define DOOM_MAP_DUKE_E1L1 8

#ifndef DOOM_MAP
#define DOOM_MAP DOOM_MAP_DUKE_E1L1
#endif

#if DOOM_MAP == DOOM_MAP_E1M1
#include "maps/doom_map_e1m1.h"
#elif DOOM_MAP == DOOM_MAP_E1M3
#include "maps/doom_map_e1m3.h"
#elif DOOM_MAP == DOOM_MAP_MAP01
#include "maps/doom_map_map01.h"
#elif DOOM_MAP == DOOM_MAP_MAP07
#include "maps/doom_map_map07.h"
#elif DOOM_MAP == DOOM_MAP_E1M2
#include "maps/doom_map_e1m2.h"
#elif DOOM_MAP == DOOM_MAP_E3M8
#include "maps/doom_map_e3m8.h"
#elif DOOM_MAP == DOOM_MAP_MAP32
#include "maps/doom_map_map32.h"
#elif DOOM_MAP == DOOM_MAP_DUKE_E1L1
#include "maps/build_map_e1l1.h"
#else
#error Invalid DOOM_MAP selection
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
