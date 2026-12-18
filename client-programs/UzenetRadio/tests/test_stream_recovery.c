#include <assert.h>
#include <stdio.h>
#include "radio_recovery.h"

int main(void)
{
    /* Healthy bursts and intentional full-buffer backpressure need no probe. */
    assert(!radio_recovery_probe_due(29u,35540u,1u,0u,0u));
    assert(radio_recovery_probe_due(30u,35540u,1u,0u,0u));
    assert(!radio_recovery_probe_due(120u,UR_RADIO_PREBUFFER_SAMPLES,1u,0u,0u));
    assert(radio_recovery_probe_due(120u,62879u,1u,0u,0u));
    assert(radio_recovery_probe_due(30u,81920u-30u*524u,1u,0u,0u));
    /* Captured hardware deadlock: 89,808 is above the 89,760 playing target
     * but below the 98,304 resume watermark. A halted player must still probe. */
    assert(!radio_recovery_probe_due(29u,89808u,0u,0u,0u));
    assert(radio_recovery_probe_due(30u,89808u,0u,0u,0u));
    assert(!radio_recovery_probe_due(30u,RADIO_STALL_BUFFER_LIMIT+48u,1u,0u,0u));
    for(uint32_t buffer=RADIO_STALL_BUFFER_LIMIT;buffer<UR_RADIO_PREBUFFER_SAMPLES;++buffer)
        assert(radio_recovery_probe_due(30u,buffer,0u,0u,0u));
    assert(!radio_recovery_probe_due(1199u,89808u,0u,1u,0u));
    /* A new station retains its startup allowance; an explicit failure does not. */
    assert(!radio_recovery_probe_due(1199u,0u,1u,1u,0u));
    assert(radio_recovery_probe_due(1200u,0u,1u,1u,0u));
    assert(radio_recovery_probe_due(30u,0u,1u,1u,1u));
    assert(!radio_recovery_probe_due(29u,0u,1u,1u,1u));

    assert(radio_recovery_pong_frames(0u)==720u);
    assert(radio_recovery_pong_frames(14303u)==720u);
    assert(radio_recovery_pong_frames(35540u)==720u);
    assert(radio_recovery_pong_frames(UINT32_MAX)==720u);
    assert(!radio_recovery_restart_due(45u,20000u,0u));
    assert(!radio_recovery_restart_due(60u,20000u,0u));
    assert(!radio_recovery_restart_due(240u,47203u,0u));
    assert(!radio_recovery_restart_due(65535u,188812u,0u));
    assert(!radio_recovery_restart_due(45u,14303u,0u));
    assert(radio_recovery_restart_due(45u,7000u,0u));
    assert(radio_recovery_restart_due(30u,35540u,1u));

    /* Replay the captured failure's 35,540-byte reserve, crossing frame wrap.
     * Probe early, but give TCP retries their complete nonblocking budget. */
    uint16_t last=65520u,ping_at=0u;
    uint8_t waiting=0u;
    uint16_t deadline=0u;
    uint32_t buffer=35540u;
    unsigned frame;
    for(frame=1u;frame<900u;++frame){
        uint16_t now=(uint16_t)(last+frame),age=(uint16_t)(now-last);
        buffer=buffer>RADIO_STALL_BANK_BYTES?buffer-RADIO_STALL_BANK_BYTES:0u;
        if(!waiting && radio_recovery_probe_due(age,buffer,1u,0u,0u)){
            waiting=1u;ping_at=now;deadline=radio_recovery_pong_frames(buffer);
            assert(buffer>0u);
        }else if(waiting && (uint16_t)(now-ping_at)>=deadline)break;
    }
    assert(waiting && frame==750u && !buffer);
    /* Buffer size cannot shorten or indefinitely extend the network budget. */
    waiting=0u;buffer=81920u;
    for(frame=1u;frame<900u;++frame){
        uint16_t now=(uint16_t)(last+frame),age=(uint16_t)(now-last);
        buffer=buffer>RADIO_STALL_BANK_BYTES?buffer-RADIO_STALL_BANK_BYTES:0u;
        if(!waiting && radio_recovery_probe_due(age,buffer,1u,0u,0u)){
            waiting=1u;ping_at=now;deadline=radio_recovery_pong_frames(buffer);
        }else if(waiting && (uint16_t)(now-ping_at)>=deadline)break;
    }
    assert(waiting && frame==750u && !buffer);
    /* A temporary six-second delivery gap must not reach reset, including
     * when the frame counter wraps. Actual new audio cancels the probe. */
    uint16_t returned=(uint16_t)(last+360u);
    assert((uint16_t)(returned-ping_at)<deadline);
    assert(!radio_recovery_probe_due(0u,UR_RADIO_PREBUFFER_BYTES,1u,0u,0u));
    puts("PASS: capacity-aware probe, twelve-second retry budget, startup grace and transient/dead links across frame wrap");
    return 0;
}
