#pragma once
#include "actor_black_control.h"

/* Native E91A's caller-owned context. timing_phase is $07DD (0,4,8,12),
   camera_low is $30, and slot is the original actor slot2..7. NPC force
   aliases ($E2+slot/$FB+slot) are explicit inputs, never adjacent C arrays. */
/* Share the existing8-byte actor frame and10-byte effect records. The named
   union fields give type40 its own context without copying/remapping buffers.
   Black controller byte offsets remain unchanged. */
typedef MmBlackFrame MmHazard40Frame;
typedef MmBlackEffects MmHazard40Effects;
typedef char MmHazard40FrameSize[sizeof(MmHazard40Frame)==8?1:-1];
typedef char MmHazard40EffectsSize[sizeof(MmHazard40Effects)==10?1:-1];

/* Complete type40 controller, including both ordered contact/impulse visits
   at its temporary V-8 position and restored position. All retained actor
   bytes survive except the native writes. Signs must be0/1 and counter0..55.
   Invalid context/state commits
   nothing. Caller owns the global timing phase, effect application, canonical
   publication and artwork. Optional world integration uses the same records. */
uint8_t MmHazard40Step(MmSpawnActor *actor,MmBlackControlPlayer players[2],
                      const MmHazard40Frame *frame,MmHazard40Effects *effects);

/* World-owned disposable inputs: pointers, kind40, slot2..7 and phase0/4/8/12
   are already guaranteed by dispatch and the packed phase accessor. Retain
   actor counter/sign validation before any mutation. No I/O is performed. */
MM_ACTOR_CODE uint8_t MmHazard40Work(MmSpawnActor *actor,MmBlackControlPlayer players[2],
                      const MmHazard40Frame *frame,MmHazard40Effects *effects);
