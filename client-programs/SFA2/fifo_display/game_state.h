#ifndef SFA2_GAME_STATE_H
#define SFA2_GAME_STATE_H
/* Shared typed layout, validated in C while runtime storage is assembly. */
struct RoundTrackers {
    union {OriginalMotion demon;uint8_t horn[6];} command[2];
    uint8_t high[2];int8_t bias[2];OriginalMotion roll[2];uint8_t buffer[2];
    OriginalMotion motion[2][2];uint8_t move[2];
    struct {uint8_t level,shot,contacts;} action[2];
    SuperFrame frame[2];uint8_t wait[2],shot,slow,divider,cpu,released,timeout;
};

typedef char RoundTrackersSize[sizeof(struct RoundTrackers)==56?1:-1];
/* Keep the debugger subobject aliases in build_fifo.py honest. */
typedef char RoundTrackerOffsets[offsetof(struct RoundTrackers,high)==12&&offsetof(struct RoundTrackers,motion)==22&&offsetof(struct RoundTrackers,move)==30&&offsetof(struct RoundTrackers,frame)==38&&offsetof(struct RoundTrackers,wait)==48&&offsetof(struct RoundTrackers,cpu)==53&&offsetof(struct RoundTrackers,timeout)==55?1:-1];
struct __attribute__((packed)) CustomComboState {
    uint8_t timer[2],flags,pause[2];
    uint16_t fraction[2];
    uint8_t invulnerable[2];
};
typedef char CustomComboStateSize[sizeof(struct CustomComboState)==11?1:-1];
typedef char CustomComboStateOffsets[offsetof(struct CustomComboState,flags)==2&&offsetof(struct CustomComboState,pause)==3&&offsetof(struct CustomComboState,fraction)==5&&offsetof(struct CustomComboState,invulnerable)==9?1:-1];
/* flags: move latch bits0/1, victim reaction bits2/3, saved air-jump bits4/5,
 * bits6/7 retain the move's crouching posture. All are simulation/rollback state. */
#endif
