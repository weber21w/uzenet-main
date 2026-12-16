/* One explicit snapshot ABI for the static campaign simulation integration. */
#pragma once
#define COURSE_ID 1
#define COURSE_WIDE_DEPTH 1
#ifdef MM_SIM_WORLD
#if defined(__AVR__) || defined(MM_WORLD_EXTERNAL)
#define COURSE_SNAPSHOT_BYTES 131
#else
#ifdef MM_WORLD_BLACK
#define COURSE_SNAPSHOT_BYTES 352
#else
#define COURSE_SNAPSHOT_BYTES 330
#endif
#endif
#else
#define COURSE_SNAPSHOT_BYTES 93
#endif
#define COURSE_MAX_SPEED 24
