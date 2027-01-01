/* Physical SNES controls mapped to the combat engine's action bits.
 * PS1 Square=Y, Triangle=X, Circle=A, Cross=B; L=Run, R=Block.
 * Menu controls remain A/Start and B.
 * SL/SR bits carry distinct low attacks inside the engine; physical shoulders
 * translate to Run/Block instead. Select debug controls stay physical.
 */
#include "psx_input.h"
#include "cpu_difficulty.h"
#include "input_queue.h"
#include <util/atomic.h>
/* SFA2's exact queue, in unused scratch. FrozenBlit uses the first
 * sizeof(FATFS)+80 bytes; the loader sector uses inactive compositor bounds. */
#define input_queue (*(InputQueue *)(walk_cache+192))
_Static_assert(sizeof(FATFS)+80<=192,"Input queue must not overlap frozen sprite scratch");
_Static_assert(192+sizeof(InputQueue)<=228,"Input queue overlaps native motion scratch");
volatile u8 mk_capture_input,mk_input_playback;
volatile u16 mk_input_raw[2];
__asm__(".global mk_input_queue\n.set mk_input_queue, walk_cache+192");
extern volatile u8 mk_paused;
/* Carry the low4 bits of MKSONY's paused WORD irq clock in spare
 * sample bits. The8-entry FIFO retains the full captured clock unambiguously. */
static volatile u16 input_irq_tick;
u16 mk_input_clock,mk_input_elapsed; /* Foreground state; IRQ only writes input_irq_tick. */
static u16 InputStamped(void){return (ReadJoypad(0)&4095)|((input_irq_tick&15)<<12);}
static void CaptureInput(void){
    if(!mk_paused)input_irq_tick++;
    if(mk_capture_input)InputQueuePushPair(&input_queue,InputStamped(),ReadJoypad(1));
}
static void InputStart(void){
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        mk_capture_input=0;memset(&input_queue,0,sizeof input_queue);
        InputQueuePushPair(&input_queue,InputStamped(),ReadJoypad(1));mk_capture_input=1;
    }
}
volatile u16 mk_psx_buttons[2];
#if MK_NETWORK
/* The network ROM always plays two people; both pads come from the agreed grant. */
#define mk_game_mode 1
volatile u8 mk_difficulty=1,mk_title_choice;
#else
u8 mk_game_mode=1,mk_title_choice;
/* Runtime difficulty is mutable; retain the three internal profiles under LTO. */
volatile u8 mk_difficulty=1;
static u16 mk_cpu_keys;
#endif
SIZE_TUNED("no-expensive-optimizations") static u16 CombatKeys(u8 player){
#if MK_NETWORK
    u16 raw=mk_input_raw[player];
#else
    u16 raw=player&&!mk_game_mode?mk_cpu_keys:mk_input_playback?mk_input_raw[player]:ReadJoypad(player);
#endif
    u16 pad=Ps1FromSnes(raw);mk_psx_buttons[player]=pad;
    if(raw&BTN_SELECT)return raw; /* Existing Select-modified debug controls. */
    u16 keys=raw&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|BTN_START);
    if(pad&PSX_SQUARE)keys|=BTN_A;
    if(pad&PSX_CROSS)keys|=BTN_SL;
    if(pad&PSX_TRIANGLE)keys|=BTN_B;
    if(pad&PSX_CIRCLE)keys|=BTN_SR;
    /* User-selected actions resolve the collapsed PS1 shoulder pairs. */
    if(pad&(PSX_R1|PSX_R2))keys|=BTN_X;
    if(pad&(PSX_L1|PSX_L2))keys|=MK_KEY_RUN;
    return keys;
}
