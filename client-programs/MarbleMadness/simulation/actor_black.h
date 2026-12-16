#pragma once
#include "actor_spawn.h"
#include "motion.h"

/* Inputs use native whole U/V and biased depth, not the player's Q4 view or
   its extra8px presentation height. Behaviors1 and42 with nonzero grounded
   qualify for pursuit. Inactive/timed-out/recovering players must retain
   their actual behavior instead of masquerading as normal players. */
typedef struct __attribute__((packed)) {
    uint16_t u,v,depth;
    uint8_t behavior,grounded;
} MmBlackPlayer;

/* Bank0 DACD/DB54 followed by8B21 when pursuit fails. Direction bits match
   MmMotionControl's native V+,U+,V-,U- order. The native parameter selects
   one of four spawn anchors; subtype2 steers V only. Red wins equal eligible
   anchor distances. Nonzero gameplay_disabled is native05CB's pursuit gate.
   Invalid/null inputs return255 without reading beyond their representation.
   This is steering only: the caller still owns cadence, physics, collision,
   visibility, cooldown, animation and transactional actor-world updates. */
uint8_t MmBlackActorAxes(const MmSpawnActor *actor,const MmBlackPlayer players[2],
                         uint8_t gameplay_disabled);

/* Native C188..C26D, after visibility/retirement and cooldown service but
   before terrain contact. Update cached steering every eighth world tick,
   apply native forces, integrate depth and U/V, perform the extra fourth-tick
   U/V integration, then reflect at the native screen-X border. The normal
   black actor's vertical sign is always reset to zero in this phase.
   The caller must still perform floor/wall response, fall transitions, player
   collisions, cooldown, drawing and publication. This phase alone is not a
   complete actor update. Unsupported inputs fail without changing actor. */
uint8_t MmBlackActorMove(MmSpawnActor *actor,const MmBlackPlayer players[2],
                         uint8_t course,uint8_t clock,uint8_t gameplay_disabled);

/* Disposable native motion scratch, never serialized. The full controller
   keeps the pre-move position and updated velocity/coordinates here through
   terrain response, avoiding an actor-store/reload round trip. On success
   only counter/depth/vertical speed have been written to actor; the caller
   must finish horizontal/fraction/sign publication. Work must not overlap
   actor or players. Unsupported/null inputs leave all records unchanged. */
typedef struct {
    MmCoordinate previous[2],position[2];
    MmMotion motion;
} MmBlackMotionWork;
uint8_t MmBlackActorMoveWork(MmSpawnActor *actor,const MmBlackPlayer players[2],
                            uint8_t course,uint8_t clock,uint8_t gameplay_disabled,
                            MmBlackMotionWork *work);
