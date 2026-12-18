#include <assert.h>
#include <string.h>
#include "amoebax_sound.h"
#include "amoebax_adpcm.h"
#include "data/amoebax_audio.h"
static u8 last_id, last_priority, calls, initialized;
static u8 last_track;
static u8 danger;
void AX_AdpcmWarning(u8 value) { danger=value; }
void AX_AdpcmMusic(u8 track) { last_track=track; }
void AX_AdpcmInit(void) { initialized=1; }
void AX_AdpcmFx(u8 id, u8 priority, u8 volume) {
    assert(volume>0); last_id=id; last_priority=priority; ++calls;
}
int main(void) {
    AX_Match m={0};
    AX_SoundInit(); assert(initialized);
    AX_SoundTitle(); assert(last_track==AX_AUDIO_TRACK_TITLE);
    AX_SoundRound(0); assert(last_track==AX_AUDIO_TRACK_BRAVE);
    AX_SoundRound(1); assert(last_track==AX_AUDIO_TRACK_FINAL);
    AX_SoundRound(2); assert(last_track==AX_AUDIO_TRACK_CLASSIC);
    AX_SoundRound(3); assert(last_track==AX_AUDIO_TRACK_BRAVE);
    AX_SoundMenuMove(); assert(last_id==AX_AUDIO_SELECT);
    m.board[0].sound_events=AX_SOUND_CLEAR;
    m.board[1].sound_events=AX_SOUND_GARBAGE_DROP;
    AX_SoundProcessFrame(&m);
    assert(last_id==AX_AUDIO_SCORE_CHAIN && last_priority==3);
    assert(!m.board[0].sound_events && !m.board[1].sound_events);
    calls=0; AX_SoundProcessFrame(&m); assert(calls==0);
    /* Attack routing after scoring must not replay the clear sample. */
    m.board[0].sound_events=AX_SOUND_SEND;
    AX_SoundProcessFrame(&m); assert(calls==0);
    m.board[0].sound_events=AX_SOUND_COUNTER;
    AX_SoundProcessFrame(&m); assert(calls==0);
    m.board[0].sound_events=AX_SOUND_SEND | AX_SOUND_COUNTER;
    AX_SoundProcessFrame(&m); assert(calls==0);
    assert(!m.board[0].sound_events);
    m.board[0].sound_events=AX_SOUND_CLEAR; m.board[0].sound_chain_depth=4;
    m.board[1].sound_events=AX_SOUND_CLEAR; m.board[1].sound_chain_depth=2;
    AX_SoundProcessFrame(&m); assert(last_id==AX_AUDIO_SCORE_CHAIN+3);
    m.board[1].sound_events=AX_SOUND_GARBAGE_DROP;
    AX_SoundProcessFrame(&m); assert(last_id==AX_AUDIO_SMALL_STONE);
    m.board[0].sound_events=AX_SOUND_STICK;
    AX_SoundProcessFrame(&m); assert(last_id==AX_AUDIO_STICK);
    m.sound_result=AX_SOUND_RESULT_LOSE;
    m.finished=1;
    AX_SoundProcessFrame(&m); assert(last_track==AX_AUDIO_TRACK_ROUND);
    m.finished=0;
    AX_SoundResetMatch(&m);
    m.board[0].phase=m.board[1].phase=AX_PHASE_FALLING;
    m.board[0].pair_index=m.board[1].pair_index=1;
    AX_SoundProcessFrame(&m); assert(!danger);
    /* Garbage entering high in an otherwise safe well never changes music. */
    m.board[0].phase=AX_PHASE_GRAVITY;
    m.board[0].cells[3]=AX_GHOST;
    for (u8 tick=0; tick<60; ++tick) { AX_SoundProcessFrame(&m); assert(!danger); }
    m.board[0].phase=AX_PHASE_GARBAGE;
    AX_SoundProcessFrame(&m); assert(!danger);
    m.board[0].cells[3]=AX_EMPTY;
    m.board[0].phase=AX_PHASE_FALLING; ++m.board[0].pair_index;
    AX_SoundProcessFrame(&m); assert(!danger);
    /* An isolated outside-column spike does not block the spawn area. */
    m.board[0].cells[AX_HIDDEN_ROWS*AX_BOARD_W]=AX_RED;
    ++m.board[0].pair_index;
    AX_SoundProcessFrame(&m); assert(!danger);
    m.board[0].cells[AX_HIDDEN_ROWS*AX_BOARD_W]=AX_EMPTY;
    m.board[1].cells[(AX_HIDDEN_ROWS+2u)*AX_BOARD_W+3u]=AX_BLUE;
    ++m.board[1].pair_index;
    AX_SoundProcessFrame(&m); assert(danger);
    /* Keep Warning through a resolving clear, until a settled recovery. */
    memset(m.board[1].cells,0,sizeof(m.board[1].cells));
    m.board[1].phase=AX_PHASE_CLEAR;
    AX_SoundProcessFrame(&m); assert(danger);
    m.board[1].phase=AX_PHASE_FALLING;
    m.board[1].cells[(AX_HIDDEN_ROWS+3u)*AX_BOARD_W+3u]=AX_BLUE;
    ++m.board[1].pair_index;
    AX_SoundProcessFrame(&m); assert(danger); /* one-row recovery buffer */
    memset(m.board[1].cells,0,sizeof(m.board[1].cells));
    ++m.board[1].pair_index;
    AX_SoundProcessFrame(&m); assert(!danger);
    /* Fullness enters at 54 of 72 visible cells, clears at 48 or fewer. */
    for (u8 y=6; y<AX_BOARD_H; ++y)
        for (u8 x=0; x<AX_BOARD_W; ++x) m.board[0].cells[y*AX_BOARD_W+x]=AX_GHOST;
    m.board[0].cells[6u*AX_BOARD_W]=AX_EMPTY;
    ++m.board[0].pair_index;
    AX_SoundProcessFrame(&m); assert(!danger); /* 53 */
    m.board[0].cells[6u*AX_BOARD_W]=AX_GHOST;
    ++m.board[0].pair_index;
    AX_SoundProcessFrame(&m); assert(danger); /* 54 */
    m.board[0].cells[6u*AX_BOARD_W]=AX_EMPTY;
    ++m.board[0].pair_index;
    AX_SoundProcessFrame(&m); assert(danger); /* 53 stays in Warning */
    memset(&m.board[0].cells[6u*AX_BOARD_W],0,AX_BOARD_W);
    ++m.board[0].pair_index;
    AX_SoundProcessFrame(&m); assert(!danger); /* 48, spawn area clear */
    AX_SoundResetMatch(&m); assert(m.sound_result==AX_SOUND_RESULT_NONE);
    return 0;
}

