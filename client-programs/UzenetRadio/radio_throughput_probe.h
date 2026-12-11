#ifndef RADIO_THROUGHPUT_PROBE_H
#define RADIO_THROUGHPUT_PROBE_H
/* Local diagnostic ROM only. All counters are foreground-owned; the RX and
 * video interrupt paths are untouched. Pending/high-water values are sampled,
 * not an assertion that every interrupt-time peak was observed. */
#if defined(RADIO_THROUGHPUT_BENCH) && RADIO_THROUGHPUT_BENCH
enum {RADIO_DROP_FORMAT,RADIO_DROP_CAPACITY,RADIO_DROP_CRC,
      RADIO_DROP_WRAPPER,RADIO_DROP_CREDIT,RADIO_DROP_COUNT};
static volatile struct {
    uint16_t drops[RADIO_DROP_COUNT],rx_peak,packets,processing_max_lines;
    uint32_t processing_lines;
    uint16_t first_fault_frame,first_fault_rx;
    uint8_t first_fault_bits,first_fault_flags;
} radio_probe;
static volatile uint8_t radio_probe_phase;
static volatile uint8_t radio_bench_static_ui,radio_bench_ready;
static volatile uint16_t radio_bench_short_fields;
static volatile uint8_t radio_bench_stall_frames;
/* The existing three-sample prefetch advances once per line. Its bank epoch
 * gives a clock modulo 256*88 lines, without enabling another interrupt or
 * repurposing a timer used for sync, the pixel clock, or audio PWM. Elapsed
 * values include video/audio preemption and have one-line resolution. */
static uint16_t radio_probe_clock(void)
{
    uint8_t epoch,again,hi,lo,hi2;
    volatile uint8_t *position=(volatile uint8_t *)&mix_pos;
    do{
        epoch=mix_bank;hi=position[1];lo=position[0];hi2=position[1];again=mix_bank;
    }while(epoch!=again || hi!=hi2);
    uint16_t offset=(((uint16_t)hi<<8)|lo)-(uint16_t)mix_buf;
    while(offset>=RADIO_BANK_SAMPLES)offset-=RADIO_BANK_SAMPLES;
    return (uint16_t)epoch*88u+offset/3u;
}
static void radio_probe_rx(void)
{
    uint16_t pending=RadioUartPending();
    if(pending>radio_probe.rx_peak)radio_probe.rx_peak=pending;
    if((radio_rx_faults&0x1du) && !radio_probe.first_fault_flags){
        radio_probe.first_fault_flags=radio_rx_faults&0x1du;
        radio_probe.first_fault_frame=GetVsyncCounter();
        radio_probe.first_fault_rx=pending;
        radio_probe.first_fault_bits=current_bits;
    }
}
#define RADIO_NOTE_DROP(reason) (++radio_probe.drops[RADIO_DROP_##reason],++packet_drops)
#else
#define RADIO_NOTE_DROP(reason) (++packet_drops)
#endif
#endif
