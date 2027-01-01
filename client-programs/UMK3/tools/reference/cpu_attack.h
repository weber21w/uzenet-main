/* GPL-3.0-or-later. Source-owned ground attack selection, not leaf processes. */
#ifndef UMK3_CPU_ATTACK_H
#define UMK3_CPU_ATTACK_H
#include "cpu_random.h"
enum Umk3CpuAction {
    UMK3_AI_INVALID,UMK3_AI_ELBOW,UMK3_AI_KNEE,UMK3_AI_SLAM,
    UMK3_AI_STALK_CROSS,UMK3_AI_SWEEP,UMK3_AI_LOW_KICK,UMK3_AI_RAPID_LOW,
    UMK3_AI_WALK_COMBOS,UMK3_AI_PROPEL,UMK3_AI_STALK_CLOSE,UMK3_AI_RUN_CLOSE,
    UMK3_AI_PERHAPS_FLIP_KICK,UMK3_AI_ZAP,UMK3_AI_FORWARD_FLIP,
    UMK3_AI_JUMP_UP_KICK,UMK3_AI_FORWARD_FLIP_KICK,UMK3_AI_RUN_NOW,
    UMK3_AI_ZONE_RETREAT,UMK3_AI_REACTION_EXIT,UMK3_AI_CROSSOVER_KICK,
    UMK3_AI_RAPID_HIGH
};
typedef struct {
    uint16_t distance; /* Full native integer-root distance, before half scaling. */
    uint8_t difficulty,cornered,opponent_airborne,towards,kano_charging,clock_tens;
} Umk3CpuAttackInput;
uint8_t umk3_cpu_attack(Umk3Random *,const Umk3CpuAttackInput *);
/* Direct source entry: does not repeat corner or distance classification. */
uint8_t umk3_cpu_attack_close(Umk3Random *,const Umk3CpuAttackInput *);
uint8_t umk3_cpu_kano_counter(Umk3Random *,const Umk3CpuAttackInput *);
#endif
