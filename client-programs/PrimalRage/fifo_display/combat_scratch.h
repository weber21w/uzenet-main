#ifndef SFA2_COMBAT_SCRATCH_H
#define SFA2_COMBAT_SCRATCH_H
/* Existing walk_cache storage, shared by sequential foreground phases only.
 * Neither scanout nor audio interrupts may use this workspace. Bytes [0,200)
 * are disposable between simulation ticks: rendering and loading own them.
 * Collision and melee resolution share [0,64), but never run concurrently.
 * A command grab can call collision detection, so its record is separate.
 * Tick inputs survive all phases. Sequence/throw lookups share [176,191):
 * they may nest under other helpers, but never call each other. */
#define COMBAT_SHAPE_OFFSET 0
#define COMBAT_GRAB_OFFSET 64
#define COMBAT_TICK_OFFSET 160
#define COMBAT_SEQUENCE_OFFSET 176
#define COMBAT_SELECTED_OFFSET 200
#define COMBAT_TABLE_OFFSET 240
#define COMBAT_SELECTED_BYTES 18
#ifdef PRIMAL_RAGE
#include "primalrage_sequence_assets.h"
#define COMBAT_SEQUENCE_DIRECTORY_BYTES PRIMAL_SEQUENCE_DIRECTORY_BYTES
#else
#define COMBAT_SEQUENCE_DIRECTORY_BYTES 392
#endif
#endif
