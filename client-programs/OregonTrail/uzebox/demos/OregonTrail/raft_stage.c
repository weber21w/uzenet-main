/* Disk-2 END.LIB -> FLOAT -> WIN, loaded from inside the outer OREGON85.UZE.
 * Exact disk graphics and BASIC rules; see A023/A028 for platform differences. */
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <keyboard.h>
#include <spiram.h>
#include <string.h>
#include "videoModeApple2/videoMode.h"
#include "ui/oregon_ui.h"
#include "resource_cache.h"
#include "party_state.h"
#include "online/oregon_online.h"
#include "online/oregon_uart.h"
#include "raft_game.h"
#include "raft_render.h"
#include "stage_handoff.h"
#include "audio/oregonAudio.h"
#include "raft_clock.h"
#include "raft_work.h"
#include "raft_graphics_work.h"
#include "raft_resume.h"
#include "raft_loss_time.h"
#include "raft_dialog_time.h"
#include "raft_dialog_render.h"
#include "raft_progress_time.h"
#include "data/generated/sd/runtime_cache.inc"
#include "data/generated/runtime/runtime_blob.inc"
#include "data/generated/raft/raft_assets.inc"
#include "data/generated/raft/raft_audio.inc"

/* Stable debugger observability, never shown as game-facing UI. */
volatile uint8_t oregon_raft_view;
OregonRaftState oregon_raft;
/* Published only after1170, while the live state may be preparing the next
 * iteration. Debuggers must not mistake that preparation for a rendered tick. */
volatile OregonRaftState oregon_raft_presented;
volatile uint16_t oregon_raft_tick_field, oregon_raft_overruns;
volatile uint16_t oregon_raft_input_field, oregon_raft_phase_overruns;
volatile uint32_t oregon_raft_body_cycles, oregon_raft_graphics_cycles;
volatile uint16_t oregon_raft_resume_accepted_field,oregon_raft_resume_restored_field;
volatile uint16_t oregon_raft_resume_compacted_field,oregon_raft_resume_next_field;
volatile uint16_t oregon_raft_resume_overruns,oregon_raft_resume_tick;
volatile uint32_t oregon_raft_resume_cycles,oregon_raft_resume_graphics_cycles;
volatile uint16_t oregon_raft_loss_start_field,oregon_raft_loss_roll_field,oregon_raft_loss_player_field;
volatile uint16_t oregon_raft_loss_end_field,oregon_raft_loss_tick,oregon_raft_loss_overruns;
volatile uint32_t oregon_raft_loss_roll_cycles,oregon_raft_loss_lead_cycles;
volatile uint16_t oregon_raft_dialog_ready_field,oregon_raft_dialog_overruns;
volatile uint32_t oregon_raft_dialog_cycles;
volatile uint8_t oregon_raft_progress_busy,oregon_raft_progress_phase,oregon_raft_progress_kind;
volatile uint16_t oregon_raft_progress_field,oregon_raft_progress_late;
volatile uint32_t oregon_raft_progress_cycles;
volatile uint16_t oregon_raft_glide_start_field,oregon_raft_glide_field,oregon_raft_glide_terminal_field;
volatile uint8_t oregon_raft_glide_phase;
volatile uint16_t oregon_raft_landing_start_field,oregon_raft_landing_draw_field,oregon_raft_landing_gate_field;
static OregonRaftWorkState work_state;
static uint8_t sound_loop_index,sound_prefix_extra;
#define audio_queue ((OregonAudioEvent *)OregonRaftGraphicsClockAudioBuffer())
_Static_assert(sizeof(raft_collision_audio)<=OREGON_RAFT_AUDIO_BYTES,"Audio workspace too small");
static uint16_t old_joy;
static uint8_t last_key;
static uint8_t inverse_text;
static volatile uint8_t key_sequence, joy_sequence, captured_key, captured_modifiers;
static volatile uint16_t captured_joy;
static uint8_t seen_key, seen_joy, rafting;
static int8_t steering_latch;

/* Poll even during the native graphics clock calculation. A short tap must
 * survive until BASIC's next keyboard sample; latest press wins. */
static void input_vsync(void){
    KeyboardPoll();
    if(KeyboardHasKey()){
        captured_modifiers=KeyboardGetModifiers();captured_key=KeyboardGetKey(true);key_sequence++;
    }
    uint16_t now=ReadJoypad(0),edge=now & (uint16_t)~old_joy;old_joy=now;
    if(edge){captured_joy=edge;joy_sequence++;}
    OregonOnlineTick(&oregon_party);
}

static void blank(void){ SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0); WaitVsync(1); }
static void show(void){ A2HgrResumeRendering(); }
static void fail(uint8_t error){ SetLedOn(); *debug_port2=error; for(;;) WaitVsync(1); }
static uint16_t collect_input(void){
    uint8_t a,b,mods,key;uint16_t edge;
    do{a=key_sequence;key=captured_key;mods=captured_modifiers;b=key_sequence;}while(a!=b);
    last_key=a==seen_key?KB_NULL:key;seen_key=a;
    do{a=joy_sequence;edge=captured_joy;b=joy_sequence;}while(a!=b);
    if(a==seen_joy)edge=0;seen_joy=a;
    if((mods&KB_FLAG_CTRL) && (last_key=='s' || last_key=='S')){
        oregon_party.sound^=1u;
        if(!oregon_party.sound) OregonAudioStopTone();
        last_key=KB_NULL;
    }
    if(rafting){
        if(last_key!=KB_NULL)steering_latch=0;
        if(last_key==KB_UP || last_key==KB_LEFT || (edge&(BTN_UP|BTN_LEFT)))steering_latch=-1;
        if(last_key==KB_DOWN || last_key==KB_RIGHT || (edge&(BTN_DOWN|BTN_RIGHT)))steering_latch=1;
    }
    return edge;
}
static uint16_t input(void){WaitVsync(1);return collect_input();}
static void print_C(uint8_t x,uint8_t y,uint16_t text){
    OregonUiPrintC(x,y,text,inverse_text);
}
static void wrapped_C(uint8_t x,uint8_t y,uint16_t text){
    char line[180]; OregonUiCopyC(line,sizeof(line),text);
    OregonUiPrintWrapped(x,y,34u,line,10u);
}
static uint8_t number(uint8_t x,uint8_t y,uint32_t value){
    char line[12]; uint8_t end=sizeof(line)-1u; line[end]=0;
    do { line[--end]=(char)('0'+value%10u); value/=10u; } while(value);
    OregonUiPrint(x,y,line+end,inverse_text);return (uint8_t)(x+sizeof(line)-1u-end);
}
static void footer(void){ print_C(7,183,OTSTR_72E3028EBF); }
static void wait_continue(void){
    for(;;){ uint16_t edge=input(); if(last_key==KB_SPACE || last_key==KB_ENTER || (edge&(BTN_A|BTN_START))) return; }
}
static void start_audio(const OregonAudioEvent *source,uint16_t bytes){
    OregonAudioStopTone();
    memcpy_P(audio_queue,source,bytes);
    if(oregon_party.sound) OregonAudioStartSequence(audio_queue);
}
/* Counter reads can straddle an interrupt on this 8-bit CPU. */
static uint16_t field(void){
    uint16_t a,b;
    do { a=GetVsyncCounter(); b=GetVsyncCounter(); } while(a!=b);
    return a;
}
static void wait_clock(const OregonRaftClock *clock){
    while(!OregonRaftClockDue(field(),clock->deadline))input();
    collect_input();
}
typedef struct {
    OregonRaftProgressTime time;
    OregonRaftClock origin;
    uint32_t total;
} DialogProgress;
extern volatile uint8_t sync_phase,sync_pulse;
/* The active HGR ISR owns SPI. A foreground transaction must finish before
 * its next entry. Reserve40 scanlines (72,800 AVR clocks) for one bounded
 * drawing batch; updates reuse the same blank interval only while it fits. */
static uint8_t dialog_blank_lines(void){
    uint8_t a,b,pulse;
    do{a=sync_phase;pulse=sync_pulse;b=sync_phase;}while(a!=b);
    if(!a)return pulse/2u+A2HGR_FIRST_RENDER_LINE;
    if(pulse<=SYNC_HSYNC_PULSES-A2HGR_FIRST_RENDER_LINE-A2HGR_HEIGHT)
        return pulse+9u+A2HGR_FIRST_RENDER_LINE;
    if(pulse>SYNC_HSYNC_PULSES-A2HGR_FIRST_RENDER_LINE)
        return pulse-(SYNC_HSYNC_PULSES-A2HGR_FIRST_RENDER_LINE);
    return 0;
}
static void dialog_progress(const OregonRaftDialogStep *step,uint8_t finished,void *context){
    DialogProgress *p=context;
    if(finished){
        oregon_raft_progress_busy=0;
        if(step->kind!=RAFT_DIALOG_CLEAR || step->index==31u+9u*step->records){
            oregon_raft_progress_kind=step->kind;oregon_raft_progress_field=field();oregon_raft_progress_phase++;
        }
        return;
    }
    uint32_t cycles=step->kind==RAFT_DIALOG_FOOTER?p->total-14u:OregonRaftProgressEstimate(&p->time,step);
    OregonRaftClock target=p->origin;OregonRaftClockAdvance(&target,cycles);
    /* Glyph-heavy batches can straddle the vertical counter update; reserve
     * their leading field. Short edges/lines complete in the current blank.
     * SPACE continues to use its separate, preserved ready clock. */
    if(step->kind==RAFT_DIALOG_FOOTER ||
        (step->kind==RAFT_DIALOG_LINE && OregonRaftProgressGlyphRows(step->text)>=94u))target.deadline--;
    wait_clock(&target);
    while(dialog_blank_lines()<40u){ClearVsyncFlag();input();}
    if((int16_t)(field()-target.deadline)>1)oregon_raft_progress_late++;
    oregon_raft_progress_cycles=cycles;oregon_raft_progress_busy=1;
}
static void return_outer(void){
    OregonAudioStopTone();
    blank(); oregon_raft_view=8;
    uint8_t destination=oregon_party.phase==OREGON_PHASE_TRAIL?OREGON_JOURNEY_STAGE:0u;
    if(!OregonPartySave(destination,&oregon_party)) fail(0xe6u);
    fail(OregonCacheEnterStage(destination));
}
static void message(uint16_t text,uint8_t backdrop,uint8_t view){
    blank(); OregonRaftDrawScreen(backdrop);
    OregonUiFillByteRect(1,62,36,52,0x7fu);
    OregonUiFillByteRect(2,66,34,44,0);
    wrapped_C(3,72,text); footer(); show(); oregon_raft_view=view; wait_continue();
}
static uint8_t choice(uint8_t count){
    uint8_t selected=1;
    blank(); OregonUiClearChars(25,145,3); OregonUiPutChar(25,145,'1',0); show();
    for(;;){
        uint16_t edge=input();
        uint8_t previous=selected;
        if(last_key>='1' && last_key<(uint8_t)('1'+count)) selected=(uint8_t)(last_key-'0');
        if(last_key==KB_UP || last_key==KB_DOWN || (edge&(BTN_UP|BTN_DOWN))) selected=selected==1u?count:1u;
        if(last_key==KB_ENTER || (edge&(BTN_A|BTN_START))) return selected;
        if(previous!=selected){ blank(); OregonUiClearChars(25,145,3); OregonUiPutChar(25,145,(uint8_t)('0'+selected),0); show(); }
    }
}
static void end_choice(void){
    for(;;){
        blank(); OregonUiClear(); OregonUiDrawFlourish(20); OregonUiDrawFlourish(160);
        print_C(2,50,OTSTR_601A7A6B45); print_C(2,63,OTSTR_58C3957C36);
        print_C(2,85,OTSTR_BCE271F1F2);
        print_C(2,108,OTSTR_7347462F70);
        print_C(2,145,OTSTR_4750B24453); show(); oregon_raft_view=1;
        if(choice(2)==1u) return;
        uint32_t toll=OregonBarlowToll(&oregon_party);
        blank(); OregonUiClear();
        print_C(2,60,OTSTR_E9A712702C); number(16,60,toll/20u);
        print_C(20,60,(toll%20u)?OTSTR_82968FCDA8:OTSTR_C13319E372);
        print_C(2,75,OTSTR_B9C87E8410);
        print_C(2,95,OTSTR_8C76E8D3D2);
        print_C(2,120,OTSTR_36D0AA9C84); show(); oregon_raft_view=2;
        if(choice(2)==1u){
            /* END.LIB 50020 uses strict MY>V; equal cash does not pass. */
            if(OregonBarlowPay(&oregon_party)){
                return_outer();
            }
            if(oregon_party.money<toll) message(OTSTR_933302C790,1,11);
        }
    }
}
static void loss_message(uint8_t type,OregonRaftClock *resume_clock){
    OregonRaftLoss loss;
    OregonRaftClock loss_clock;
    DialogProgress progress;
    OregonRaftWorkState before_work=work_state;
    uint8_t population=0;
    for(uint8_t i=0;i<5;i++)population+=!!(oregon_party.alive&(1u<<i));
    {
        OregonRaftClockReset(&loss_clock,field());
        oregon_raft_loss_start_field=loss_clock.deadline;oregon_raft_loss_tick=oregon_raft.tick;
        oregon_raft_loss_roll_field=oregon_raft_loss_player_field=oregon_raft_loss_end_field=0;
        oregon_raft_dialog_ready_field=0;
        oregon_raft_progress_phase=0;
    }
    if(type==1u) oregon_raft.rock_active[oregon_raft.collision-2u]=0;
    {
        OregonRaftLossWork work;OregonRaftApplyLossWork(&oregon_party,type,&loss,&work);
        uint32_t cycles=OregonRaftLossEstimate(&before_work,&oregon_party,population,type,&loss,&work);
        oregon_raft_loss_roll_cycles=cycles;OregonRaftClockAdvance(&loss_clock,cycles);
        if((int16_t)(field()-loss_clock.deadline)>0)oregon_raft_loss_overruns++;
        wait_clock(&loss_clock);oregon_raft_loss_roll_field=field();
    }
    uint8_t records=0;
    for(uint8_t i=0;i<5u;i++) if(loss.drowned&(1u<<i)) records++;
    for(uint8_t i=0;i<7u;i++) if(loss.items[i]) records++;
    uint8_t play=oregon_party.sound;
    if(type<2u){
        if(play && !(before_work.flags&RAFT_WORK_SOUND_LOOP)){
            sound_loop_index=before_work.variables+((before_work.flags&RAFT_WORK_LOSS)?0u:3u);
            sound_prefix_extra=(before_work.flags&RAFT_WORK_SIGN)?26u:0u;
        }
    }
    OregonRaftWorkLoss(&work_state,records,type<2u && play);
    /*950 does not allocate the collision-only H1 array. */
    if(type==2u)work_state.flags=(work_state.flags&~RAFT_WORK_H1)|(before_work.flags&RAFT_WORK_H1);
    /* FLOAT740 rolls losses first, then plays four complete sweeps. */
    if(type<2u && play){
        uint8_t mode=(before_work.flags&RAFT_WORK_SOUND_LOOP)?4u:
            ((before_work.flags&RAFT_WORK_TEXT_ARRAY || records)?1u:0u)|
            ((before_work.flags&RAFT_WORK_H1 || loss.drowned)?2u:0u);
        uint8_t slot=sound_loop_index<59u?0u:(sound_loop_index>68u?9u:sound_loop_index-59u);
        uint32_t lead=pgm_read_word(&raft_player_lead[slot][mode])+sound_prefix_extra;
        oregon_raft_loss_lead_cycles=lead;OregonRaftClockAdvance(&loss_clock,lead);wait_clock(&loss_clock);
        oregon_raft_loss_player_field=field();
        start_audio(raft_collision_audio,sizeof(raft_collision_audio));
        while(OregonAudioSequenceBusy()) WaitVsync(1);
        OregonRaftGraphicsClockScratchReset();
        OregonRaftClockAdvance(&loss_clock,541025UL);
    }else if(type<2u){
        oregon_raft_loss_lead_cycles=5022u;OregonRaftClockAdvance(&loss_clock,5022u);wait_clock(&loss_clock);
    }
    /* A quiet950 loss roll ends directly at960 without opening a window. */
    if(type==2u && !records){*resume_clock=loss_clock;return;}
    {
        oregon_raft_loss_end_field=field();
        uint32_t cycles=OregonRaftDialogEstimate(work_state.variables,&oregon_party,type,&loss);
        progress.origin=loss_clock;progress.total=cycles;
        OregonRaftProgressReset(&progress.time,work_state.variables,loss.destroyed?0u:records);
        oregon_raft_dialog_cycles=cycles;OregonRaftClockAdvance(&loss_clock,cycles);
    }
    /*950 shares the timed window but skips population compaction below. */
    blank();OregonRaftSaveScene();
    show();oregon_raft_view=15;
    OregonRaftDrawLossDialogTimed(&oregon_party,type,&loss,dialog_progress,&progress);
    OregonRaftResumeTime resume;
    OregonRaftResumeEstimate(work_state.variables,&oregon_party,&oregon_raft,loss.destroyed?0u:records,&resume);
    {
        /* Original &SPACE clears the key latch after constructing the window.
         * Discard pre-poll acknowledgments, including edges captured by vsync.
         * Painting follows source drawing stages; transient pixels inside a
         * stage remain a bounded native update rather than a scanline replay. */
        oregon_raft_view=15;
        if((int16_t)(field()-loss_clock.deadline)>0)oregon_raft_dialog_overruns++;
        wait_clock(&loss_clock);oregon_raft_dialog_ready_field=field();
    }
    oregon_raft_view=5;wait_continue();
    {
        OregonRaftClockReset(resume_clock,field());
        oregon_raft_resume_accepted_field=field();oregon_raft_resume_tick=oregon_raft.tick;
        oregon_raft_resume_restored_field=0;oregon_raft_resume_compacted_field=0;oregon_raft_resume_next_field=0;
        oregon_raft_resume_graphics_cycles=0;
        /* The Apple key latch retains arrows pressed after acknowledgment
         * through restore/compaction until the next1090 sample. */
        steering_latch=0;rafting=type<2u;
    }
    blank();OregonRaftRestoreScene();
    show();
    oregon_raft_view=14;
    {
        OregonRaftClockAdvance(resume_clock,resume.restore);wait_clock(resume_clock);
        oregon_raft_resume_restored_field=field();
    }
    if(type==2u) return;
    OregonRaftFinishLoss(&oregon_party);oregon_raft.moved=1u;
    {
        OregonRaftClockAdvance(resume_clock,resume.compact);wait_clock(resume_clock);
        oregon_raft_resume_compacted_field=field();
    }
    uint32_t graphics=0;
    if(type==1u){
        graphics=OregonRaftGraphicsClockPut(oregon_raft.collision-1u,275,0);
        /* Source770 removes the struck rock after restoring the picture and
         * compacting names. Keep it visible until this boundary. */
        blank();OregonRaftDrawFrame(&oregon_raft);show();
    }
    if(!oregon_party.alive){
        rafting=0;
        oregon_party.phase=OREGON_PHASE_DEAD; oregon_party.simulation_flags|=OREGON_DEATH_NO_TOMB;oregon_raft_view=9;
        message(OTSTR_629C96C959,0,9); return_outer();
    }
    {
        OregonRaftClockAdvance(resume_clock,resume.tail+graphics);
        oregon_raft_resume_cycles=resume.restore+resume.compact+resume.tail+graphics;
        oregon_raft_resume_graphics_cycles=graphics;
        if((int16_t)(field()-resume_clock->deadline)>0){
            oregon_raft_resume_overruns++;OregonRaftClockReset(resume_clock,field());
        }
        wait_clock(resume_clock);oregon_raft_resume_next_field=field();
    }
}
static __attribute__((noinline)) void draw_arrival_score(uint8_t scale){
    blank(); OregonUiClear();
    /* WIN606: black heading on a solid white band; all score rows stay normal. */
    OregonUiFillByteRect(2,0,36,12,0x7fu);
    inverse_text=1u;print_C(5,2,OTSTR_EC91547BA8);inverse_text=0u;
    uint32_t total=0;
    for(uint8_t i=0;i<8u;i++){
        uint32_t amount=OregonArrivalQuantity(&oregon_party,i);
        uint8_t y=(uint8_t)(30u+i*9u),label=i?8u+(i-1u)*2u+(amount!=1u):(oregon_party.health/35u)*2u+(amount!=1u);
        uint16_t text;OregonCacheRead(OTCACHE_UZEBLOB_OFFSET+OTBLOB_SCORE_LABELS_OFFSET+(uint16_t)label*2u,&text,2);
        if(i==7u){
            OregonUiPutChar(3,y,'$',0);uint8_t x=number(4,y,amount/20u),cents=(amount%20u)*5u;
            OregonUiPutChar(x,y,'.',0);OregonUiPutChar(x+1u,y,'0'+cents/10u,0);OregonUiPutChar(x+2u,y,'0'+cents%10u,0);
        }else number(3,y,amount);
        OregonUiMeccPrintC(i==7u?105u:56u,y,text,1u,0);
        uint32_t points=OregonArrivalPointsScaled(&oregon_party,i,scale);total+=points;number(35,y,points);
    }
    if(oregon_party.occupation>1u){
        uint16_t text;OregonCacheRead(OTCACHE_UZEBLOB_OFFSET+OTBLOB_SCORE_REVEAL_OFFSET+(uint16_t)(oregon_party.occupation-2u)*2u,&text,2);
        wrapped_C(3,137,text);
    }
    print_C(26,111,OTSTR_18E872BE23); number(35,111,total);
    footer();
}
static void arrival(void){
    oregon_party.phase=OREGON_PHASE_ARRIVED; oregon_party.landmark=17;
    oregon_party.next_landmark=17; oregon_party.leg_remaining=0;
    /* WIN 100/601/955 plays MS17 on the landscape, before the quiet popup. */
    blank(); OregonRaftDrawScreen(2); OregonUiFillByteRect(0,160,40,20,0x7fu);
    inverse_text=1u;
    print_C(5,162,OTSTR_08C9601859);
    uint16_t month;OregonCacheRead(OTCACHE_UZEBLOB_OFFSET+OTBLOB_SCORE_MONTHS_OFFSET+(uint16_t)(oregon_party.month-1u)*2u,&month,2);
    print_C(8,172,month); number(19,172,oregon_party.day);
    OregonUiPutChar(21,172,',',1u); number(23,172,oregon_party.year);
    inverse_text=0u;footer();
    start_audio(raft_arrival_audio,sizeof(raft_arrival_audio)); show(); oregon_raft_view=12;
    for(;;){
        uint16_t edge=input();
        if(last_key==KB_SPACE || last_key==KB_ENTER || (edge&(BTN_A|BTN_START))) break;
        if(oregon_party.sound && !OregonAudioSequenceBusy()) OregonAudioStartSequence(audio_queue);
    }
    OregonAudioStopTone();
    message(OTSTR_EBE89B4402,2,6);
    uint8_t scale=1u;
    for(;;){
        draw_arrival_score(scale);
        show();oregon_raft_view=scale==oregon_party.occupation?7u:17u;wait_continue();
        if(scale==oregon_party.occupation)break;
        scale=oregon_party.occupation;
    }
    return_outer();
}
static void river_picture(const OregonRaftClock *clock,uint8_t position,uint8_t lead_fields){
    OregonRaftClock target=*clock;target.deadline-=lead_fields;wait_clock(&target);
    blank();oregon_raft.position=position;OregonRaftDrawGlide(position);show();
}
static void river_arrival(OregonRaftClock *clock){
    oregon_raft_landing_start_field=field();
    OregonRaftClockAdvance(clock,OREGON_RAFT_LANDING_PRELUDE+OregonRaftGraphicsClockPut(0,220,79));
    /*900 has a shorter prelude; reserve its preceding three fields so the
     * blank/draw/resume batch completes near the source picture boundary. */
    river_picture(clock,17,3);oregon_raft_view=16;
    oregon_raft_landing_draw_field=field();
    OregonRaftClockAdvance(clock,OREGON_RAFT_LANDING_TAIL);wait_clock(clock);
    oregon_raft_landing_gate_field=field();arrival();
}
static void missed_glide(OregonRaftClock *clock){
    uint8_t phase=RAFT_GLIDE_FIRST;
    oregon_raft_glide_start_field=field();oregon_raft_glide_phase=0;
    oregon_raft.visible=1;
    /*960 freezes scenery/RNG. Count the actual DPB call separately from its
     * BASIC setup/NEXT work; retain the fractional clock through restoration. */
    for(uint8_t position=oregon_raft.position;position<=17u;position++){
        uint32_t cycles=OregonRaftGlideWork(&work_state,position,phase);
        cycles+=OregonRaftGraphicsClockPut(0,84+8*position,5*(int16_t)position-6);
        OregonRaftClockAdvance(clock,cycles);
        river_picture(clock,position,2);oregon_raft_view=13;
        oregon_raft_glide_field=field();oregon_raft_glide_phase++;
        if(phase<RAFT_GLIDE_NEXT)phase++;
    }
    OregonRaftClockAdvance(clock,OregonRaftGlideWork(&work_state,17,phase==RAFT_GLIDE_NEW_B?RAFT_GLIDE_END_NEW_B:RAFT_GLIDE_END));
    wait_clock(clock);oregon_raft_glide_terminal_field=field();
    river_arrival(clock);
}
int main(void){
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    if(SpiRamInitGetSize()<2u) fail(0xe2u);
    ClearVsyncFlag(); WaitVsync(1);
    A2VideoUseBootSafe(); SetRenderingParameters(A2BOOT_SAFE_FIRST_RENDER_LINE,A2BOOT_SAFE_LINES); WaitVsync(1);
    uint8_t error=OregonCacheInitFilesystem();
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0); A2VideoUseHgr();
    if(error) fail(error);
    if(!OregonPartyLoad(OREGON_RAFT_STAGE,&oregon_party)) fail(OregonCacheEnterStage(0));
    if(oregon_party.phase!=OREGON_PHASE_RAFT || oregon_party.landmark<16u) fail(OregonCacheEnterStage(0));
    error=OregonCacheLocatePackedDependency(); if(error) fail(error);
    while(!OregonCacheReady()){ error=OregonCacheLoadNextSector(); if(error) fail(error); WaitVsync(1); }
    OregonOnlineStart();
    A2HgrSetFramebuffer(0,0); old_joy=ReadJoypad(0);SetUserPostVsyncCallback(input_vsync);
    error=OregonDependencyLoadToSpi(OTDEP_RAFT_BIN_OFFSET,RAFT_ASSET_BYTES,RAFT_ASSET_BANK,RAFT_ASSET_BASE);
    if(error) fail(error);
    A2HgrSetFramebuffer(0,0);old_joy=ReadJoypad(0);
    if(oregon_party.landmark==17u) arrival();
    end_choice();
    message(OTSTR_902B756889,1,3);
    message(OTSTR_8D478CDD3E,1,10);
    OregonRaftBegin(&oregon_party);OregonRaftInit(&oregon_raft);
    blank();OregonRaftRenderBegin();show();
    OregonRaftWorkReset(&work_state);OregonRaftGraphicsClockReset();
    OregonRaftClock clock;OregonRaftClockReset(&clock,field());
    rafting=1;steering_latch=0;
    for(;;){
        OregonRaftState before=oregon_raft;OregonRaftWorkTime time;
        OregonRaftPrepare(&oregon_raft,&oregon_party);
        OregonRaftClockAdvance(&clock,OregonRaftWorkInput(&work_state,&before,&oregon_raft));
        wait_clock(&clock);oregon_raft_input_field=field();
        int8_t key=steering_latch;steering_latch=0;
        OregonRaftSteer(&oregon_raft,key);
        OregonRaftWorkComplete(&work_state,&before,&oregon_raft,key,&time);
        uint32_t graphics=OregonRaftGraphicsClockTick(&before,&oregon_raft);
        oregon_raft_graphics_cycles=graphics;
        oregon_raft_body_cycles=time.input+time.steering+time.checks+time.tail+graphics;
        OregonRaftClockAdvance(&clock,time.steering+time.checks);
        if((int16_t)(field()-clock.deadline)>0)oregon_raft_phase_overruns++;
        wait_clock(&clock);
        if(oregon_raft.outcome){
            rafting=0;
            if(oregon_raft.outcome==OREGON_RAFT_LANDED)river_arrival(&clock);
            loss_message(2u,&clock);missed_glide(&clock);
        }
        blank(); OregonRaftDrawFrame(&oregon_raft); show(); oregon_raft_view=4;
        OregonRaftClockAdvance(&clock,time.tail+graphics);
        if((int16_t)(field()-clock.deadline)>0){
            oregon_raft_overruns++;OregonRaftClockReset(&clock,field());
        }
        wait_clock(&clock);
        oregon_raft_presented=oregon_raft;oregon_raft_tick_field=field();
        if(oregon_raft.collision){
            rafting=0;
            loss_message(oregon_raft.collision>1u?1u:0u,&clock);
        }else{
            OregonRaftClockAdvance(&clock,OREGON_RAFT_LOOP_CYCLES);wait_clock(&clock);
        }
    }
}
