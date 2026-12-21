/* Previous production inline-assembly implementation and pointer table. */
void __attribute__((naked,noinline)) PlayerSwap(void){
    /* One bytewise loop shares the swap code across both player contexts. */
    _Static_assert(__builtin_offsetof(__typeof__(other),x)==14&&sizeof(other)==33,
                   "Update PlayerSwap traversal when the player layout changes");
    /* Entries follow other exactly: seven words, then individual bytes.
     * Sequential traversal avoids storing an offset and size per field. */
    static volatile void *const fields[] PROGMEM={
#define SWAP(a,b) &a
    SWAP(player_px,px),SWAP(player_py,py),SWAP(player_health,health),
    SWAP(player_treasure,treasure),SWAP(player_moves,moves),
    SWAP(s240_x,cx),SWAP(s240_y,cy),SWAP(player_x,x),SWAP(player_y,y),
    SWAP(player_direction,direction),SWAP(player_keys,keys),SWAP(player_bombs,bombs),
    SWAP(player_pose,pose),SWAP(player_attack,attack),SWAP(player_invulnerable,invulnerable),
    SWAP(player_dirty,dirty),SWAP(bomb_held,held),
    SWAP(player_firing,firing),SWAP(player_rank,rank),SWAP(player_notice,notice),SWAP(player_exit,exit),
    SWAP(player_class,character),SWAP(player_upgrades,upgrades),SWAP(player_teleport,teleport),
    SWAP(player_repellent,repellent),SWAP(player_repellent_time,repellent_time)
#undef SWAP
    };
    /* Foreground-only AVR loop. Y is callee-saved; all other touched
     * registers are call-clobbered, and r1 remains zero. */
    asm volatile(
        "push r28\n\tpush r29\n\t"
        "ldi r26,lo8(%0)\n\tldi r27,hi8(%0)\n\t"
        "ldi r30,lo8(%1)\n\tldi r31,hi8(%1)\n\t"
        "ldi r18,0\n"
        "1: lpm r28,Z+\n\tlpm r29,Z+\n\t"
        "ldi r19,1\n\tcpi r18,7\n\tbrsh 2f\n\tinc r19\n"
        "2: ld r20,X\n\tld r21,Y\n\tst X+,r21\n\tst Y+,r20\n\t"
        "dec r19\n\tbrne 2b\n\t"
        "inc r18\n\tcpi r18,%2\n\tbrlo 1b\n\t"
        "pop r29\n\tpop r28\n\tret\n"
        : : "i"(&other),"i"(fields),"M"(sizeof(fields)/sizeof(fields[0])) : "memory");
}
