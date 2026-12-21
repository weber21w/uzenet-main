#ifndef SFA2_COMBAT_SCRATCH_H
#define SFA2_COMBAT_SCRATCH_H
/* Existing walk_cache storage, shared by sequential foreground phases only.
 * Neither scanout nor audio interrupts may use this workspace. Bytes [0,200)
 * are disposable between simulation ticks: rendering and loading own them.
 * Collision and melee resolution share [0,64), but never run concurrently.
 * A command grab can call collision detection, so its record is separate.
 * Contact region/first-spark scratch55..63 stays below the grab record;
 * region mask57 survives the two contacts into melee resolution.
 * Tick inputs survive all phases. Sequence/throw lookups share [176,191):
 * they may nest under other helpers, but never call each other. Lifecycle
 * fighter selection alone may read a22-byte registry record into [176,198);
 * presentation uses [176,182). Both precede/replace combat for that work unit.
 * Neither touches tick inputs [160,172) or selected banks [200,236). */
#define COMBAT_SHAPE_OFFSET 0
#define COMBAT_GRAB_OFFSET 64
#define COMBAT_TICK_OFFSET 160
#define COMBAT_FRAME_OFFSET 172
#define COMBAT_FRAME_CONTEXT 174
#define COMBAT_PAUSED_OFFSET 175
#define COMBAT_SEQUENCE_OFFSET 176
#define COMBAT_SELECTED_OFFSET 200
#define COMBAT_TABLE_OFFSET 240
#define COMBAT_SELECTED_BYTES 18
#define COMBAT_CUSTOM_OFFSET 236
#define COMBAT_SEQUENCE_DIRECTORY_BYTES 392
#endif
