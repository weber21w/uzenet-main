#!/usr/bin/env python3
"""Execute the actual action/watchdog functions through a UART-owner handoff."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
source=(root/'UzenetRadio.c').read_text()
assert 'stall_pong_frames' not in source, 'Use the full-width fixed policy without a truncated cached deadline'
def function(name):
    start=source.index('static void '+name+'(void)\n{')
    pos=source.index('{',start);depth=1;end=pos+1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]

harness=r'''
#include <assert.h>
#include <stdio.h>
#include "radio_recovery.h"
#define PSTR(s) (s)
static const char radio_text_favorites_failed[]="FAVORITES REQUEST FAILED";
enum {RADIO_ACTION_NONE,RADIO_ACTION_PLAY_SELECTED,RADIO_ACTION_FAVORITES,
      RADIO_ACTION_RESUME_LAST,RADIO_ACTION_RECONNECT_NETWORK};
enum {RADIO_STALL_NONE,RADIO_STALL_PING,RADIO_STALL_RESTART,RADIO_LIST_FAVORITES};
static uint8_t pending_action,network_ui,bootstrap_owns_uart;
static uint8_t streaming_requested=1,paused,stall_stage,stream_failure,server_pong_received;
static uint8_t radio_boot_attempted=1,radio_fast_baud=1;
static uint16_t client_frame_clock=100,last_audio_tick=1,recovery_tick=10;
static uint32_t jitter_count=15000;
static uint8_t station_connecting,playback_started=1;
static struct {uint8_t logged_in;} room_parser={1};
static unsigned resets,pings,restarts;
static void play_selected(void){}
static uint8_t request_list(uint8_t mode){(void)mode;return 1;}
static void set_status_P(const char *s){(void)s;}
static uint8_t send_resume_last(void){return 1;}
static uint8_t send_ping(void){pings++;return 1;}
static uint8_t send_restart(void){restarts++;return 1;}
static void network_begin(uint8_t reconnecting){
    assert(reconnecting && !radio_fast_baud && !radio_boot_attempted);
    resets++;network_ui=1;bootstrap_owns_uart=1;
}
'''
test=r'''
int main(void){
    /* The main loop enters with !network_ui, but the action changes it.
     * Expired old Ping state must not queue another reset in that iteration. */
    stall_stage=RADIO_STALL_PING;pending_action=RADIO_ACTION_RECONNECT_NETWORK;
    perform_pending_action();service_stream_recovery();
    assert(resets==1 && pending_action==RADIO_ACTION_NONE && !pings && !restarts);
    /* A failed reconnect may return NET_READY while its buffered audio plays.
     * Its UART bootstrap flag can still be set; the live watchdog must resume
     * so that path can retry rather than leaving the player stuck. */
    network_ui=0;stall_stage=RADIO_STALL_NONE;
    service_stream_recovery();
    assert(pending_action==RADIO_ACTION_NONE && pings==1);
    /* Replay the physical89808-sample deadlock through the actual watchdog.
     * Healthy playback can wait above75%; a halted player must still probe. */
    bootstrap_owns_uart=0;pings=0;playback_started=1;jitter_count=RADIO_STALL_BUFFER_LIMIT+48u;
    service_stream_recovery();assert(!pings);
    playback_started=0;service_stream_recovery();assert(pings==1);
    /* Actual watchdog: TCP may recover after six seconds, even after the
     * audio ring empties. Wait the full twelve seconds across frame wrap. */
    pending_action=RADIO_ACTION_NONE;stall_stage=RADIO_STALL_PING;
    server_pong_received=0;recovery_tick=65400u;jitter_count=0;
    for(unsigned age=0;age<720u;++age){
        client_frame_clock=(uint16_t)(recovery_tick+age);
        service_stream_recovery();assert(pending_action==RADIO_ACTION_NONE);
    }
    ++client_frame_clock;service_stream_recovery();
    assert(pending_action==RADIO_ACTION_RECONNECT_NETWORK);
    /* The captured startup wedge: healthy TLS answers every Ping, but no
     * audio arrives and each new CONNECTING used to restart the grace period.
     * Keep the source restart deadline, including across the frame wrap. */
    pending_action=RADIO_ACTION_NONE;network_ui=0;stall_stage=RADIO_STALL_RESTART;
    station_connecting=1;last_audio_tick=123;recovery_tick=65000;
    client_frame_clock=(uint16_t)(recovery_tick+1199u);
    source_connecting();service_stream_recovery();
    assert(stall_stage==RADIO_STALL_RESTART && last_audio_tick==123 && !pending_action);
    ++client_frame_clock;source_connecting();service_stream_recovery();
    assert(pending_action==RADIO_ACTION_RECONNECT_NETWORK);
    puts("PASS: action-to-network handoff cannot queue a duplicate reconnect; buffered failure can retry after the network task ends");
}
'''
with tempfile.TemporaryDirectory(prefix='radio-recovery-handoff-') as temp:
    path=Path(temp)/'handoff.c';exe=Path(temp)/'handoff'
    path.write_text(harness+function('perform_pending_action')+'\n'+function('service_stream_recovery')+'\n'+function('source_connecting')+test)
    subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-I'+str(root),str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
