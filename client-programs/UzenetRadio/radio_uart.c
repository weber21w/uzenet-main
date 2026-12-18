#include "radio_uart.h"
#include <avr/io.h>

volatile uint8_t radio_rx_buf[RADIO_RX_BYTES];
/* Single producer (HSync ISR) owns head; foreground owns the read cursor.
 * Two published tail slots let the ISR see a coherent 16-bit pointer without
 * ever masking interrupts or waiting for the foreground to finish a store. */
volatile uint16_t radio_rx_head = (uint16_t)radio_rx_buf;
volatile uint16_t radio_rx_tail[2] = {(uint16_t)radio_rx_buf,(uint16_t)radio_rx_buf};
volatile uint8_t radio_rx_tail_slot;
static uint16_t radio_rx_read_head = (uint16_t)radio_rx_buf;
static uint16_t radio_rx_read_tail = (uint16_t)radio_rx_buf;
volatile uint8_t radio_rx_faults;
volatile uint8_t radio_rx_wrap_epoch;
/* Foreground sampled high-water mark; the ISR gains no instructions. */
uint16_t radio_rx_peak;

static uint16_t radio_head_snapshot(void)
{
    const volatile uint8_t *bytes=(const volatile uint8_t *)&radio_rx_head;
    uint8_t high,low,epoch;
    /* A producer wrap can return the head to the same SRAM page.
     * Include a wrap epoch so high/low/high cannot accept that ABA case.
     * The producer cannot traverse the configured ring twice in one field. */
    do{
        epoch=radio_rx_wrap_epoch;high=bytes[1];low=bytes[0];
    }while(high!=bytes[1] || epoch!=radio_rx_wrap_epoch);
    uint16_t head=((uint16_t)high<<8)|low,tail=radio_rx_read_tail;
    uint16_t pending=head>=tail?head-tail:RADIO_RX_BYTES-(tail-head);
    if(pending>radio_rx_peak)radio_rx_peak=pending;
    return head;
}

static void radio_publish_tail(uint16_t tail)
{
    uint8_t next=radio_rx_tail_slot^1u;
    radio_rx_tail[next]=tail;
    /* Volatile accesses publish both bytes before the atomic 8-bit selector. */
    radio_rx_tail_slot=next;
}

#if defined(RADIO_THROUGHPUT_BENCH) && RADIO_THROUGHPUT_BENCH
uint16_t RadioUartPending(void)
{
    uint16_t head=radio_head_snapshot(),tail=radio_rx_read_tail;
    return head>=tail?head-tail:RADIO_RX_BYTES-(tail-head);
}
#endif

void RadioUartReset(void)
{
    /* Discard existing bytes without writing the producer's live cursor. */
    radio_rx_read_head=radio_rx_read_tail=radio_head_snapshot();
    radio_publish_tail(radio_rx_read_tail);
    radio_rx_faults=0u;radio_rx_peak=0u;
}

int16_t RadioUartPeek(void)
{
    uint16_t tail=radio_rx_read_tail;
    if(radio_rx_read_head==tail)radio_rx_read_head=radio_head_snapshot();
    return radio_rx_read_head==tail ? -1 : *(volatile uint8_t *)tail;
}

int16_t RadioUartRead(void)
{
    uint16_t tail=radio_rx_read_tail;
    if(radio_rx_read_head==tail){
        radio_rx_read_head=radio_head_snapshot();
        if(radio_rx_read_head==tail){radio_publish_tail(tail);return -1;}
    }
    uint8_t value=*(volatile uint8_t *)tail++;
    if(tail==(uint16_t)(radio_rx_buf+RADIO_RX_BYTES))tail=(uint16_t)radio_rx_buf;
    radio_rx_read_tail=tail;
    /* Release in 16-byte groups: at most 15 free bytes remain unpublished.
     * This removes two-slot publication work from the per-byte hot path. */
    if(!(tail&15u))radio_publish_tail(tail);
    return value;
}

/* Bulk payload copy amortizes snapshots/publication without dispatching a frame.
 * Stop at the caller's bound, the current producer snapshot, or ring wrap. */
uint8_t RadioUartReadBlock(uint8_t *dst,uint8_t capacity)
{
    uint16_t tail=radio_rx_read_tail;
    uint16_t head=radio_rx_read_head;
    if(tail==head)radio_rx_read_head=head=radio_head_snapshot();
    uint8_t count=0u;
    while(count<capacity && tail!=head){
        dst[count++]=*(volatile uint8_t *)tail++;
        if(tail==(uint16_t)(radio_rx_buf+RADIO_RX_BYTES)){
            tail=(uint16_t)radio_rx_buf;
            break;
        }
    }
    radio_rx_read_tail=tail;
    radio_publish_tail(tail);
    return count;
}

uint8_t *RadioUartBorrowForSd(uint8_t *saved_control)
{
    *saved_control=UCSR0B;
    UCSR0B=*saved_control & (uint8_t)~_BV(RXEN0);
    RadioUartReset();
    return (uint8_t *)radio_rx_buf;
}
void RadioUartReleaseFromSd(uint8_t saved_control)
{
    RadioUartReset();
    UCSR0B=saved_control;
}
