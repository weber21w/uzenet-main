#include "QbertNet.h"
#include "../QbertCoproc.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "compat.h"
QbertNetwork qbert_net;
void QbertNetTickApplied(void) __attribute__((noinline));
void QbertNetTickApplied(void) {__asm__ __volatile__("" ::: "memory");}
extern volatile u8 uart_rx_head, uart_rx_tail;
extern volatile u8 g_cp_receiving;
static const u8 setup_template[25] PROGMEM = {
    0, 0, UM_START, 'Q','B','E','R','T','C','P','1',
    QBERT_COMPAT_BYTES, 0,0,0,0, 1,2, 0x81, UM_AUTO_DELAY|4, 0,0
};
/* Default provisioned baud is 9600. No hostname or credentials in the ROM. */
static u16 Now(void) {
    return GetVsyncCounter()*17;
}
void um_drive(u8 low) { PORTA &= ~(1<<PA7); if(low)DDRA |= 1<<PA7; else DDRA &= ~(1<<PA7); }
u8 um_pin(void) { return !!(PINA & (1<<PA7)); }
u8 um_write(u8 b) { return UartSendChar(b) == 0; }
static void Fault(u8 error) {
    qbert_net.error = error;
    qbert_net.pad.phase = UMP_FAILED;
    um_abort(&qbert_net.serial);
}
void QbertNetPause(void) {
    QbertUartPoll();
    u8 receiving=g_cp_receiving;
    g_cp_receiving=0;um_flow(&qbert_net.serial,0);
    if(receiving && qbert_cp_ready==2)QbertUartSettle();
}
void QbertNetQuiesce(void) {
    /* A response can arrive while an idempotent retry is still encoding.
     * Finish its whole UART-v4 record before sending any coprocessor bytes. */
    while(qbert_net.serial.length)QbertNetPoll();
    while(!(UCSR0A & (1<<TXC0)))QbertNetPoll();
    QbertNetPause();
}
void QbertNetMuxByte(u8 byte) {
    /* Duplicate replies during rendering are transport acknowledgements.
     * The accepted RUN has already been simulated exactly once. */
    if(byte==UN_DELIM && qbert_net.serial.rx.count>=2)QbertNetPause();
    (void)um_byte(&qbert_net.serial,byte);
}
void QbertNetBegin(u8 mode) {
    /* Release PA7 before restarting the module and discard previous session. */
    u8 restart = qbert_net.pad.phase != UMP_OFF;
    DDRA &= ~(1 << PA7); PORTA &= ~(1 << PA7);
    UCSR0B = 0;
    PORTD &= ~(1 << PD3); DDRD &= ~(1 << PD3);
    if(restart) {
        DDRD |= 1 << PD3;WaitVsync(2);DDRD &= ~(1 << PD3);
    }
    /* ESP reset completes after its boot banner; do not pulse GPIO0 during boot. */
    WaitVsync(150);
    memset(&qbert_net, 0, sizeof(qbert_net));
    qbert_net.mode = mode;
    InitUartRxBuffer(); InitUartTxBuffer();
    UCSR0A = 0; UBRR0H = 0; UBRR0L = 185;
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
    UCSR0B = (1 << RXEN0) | (1 << TXEN0);
    /* UART setup can restart the firmware adapter's pin sampler. Qualify
     * released PA7 after configuration, before the frame-quantized handshake. */
    WaitVsync(12);
    InitUartRxBuffer(); InitUartTxBuffer();
    memcpy_P(qbert_net.body, setup_template, sizeof(setup_template));
    qbert_net.body[14] ^= mode & 1; /* Classic and Adventure never automatch. */
    ump_begin(&qbert_net.serial, &qbert_net.pad, qbert_net.body, Now(), 12, 2);
}
void QbertNetPoll(void) {
    UnMinimal *s = &qbert_net.serial;
    UnPad *p = &qbert_net.pad;
    u8 budget = 32;
    if(p->phase == UMP_OFF || p->phase == UMP_FAILED) return;
    QbertUartPoll();
    /* Gameplay keeps the coprocessor baud. Apply the same scanline-aware
     * receive gate to UART-v4 replies, including while reading controllers. */
    u8 receiving=(p->phase!=UMP_ROOM && p->phase!=UMP_RUN)||qbert_net.checking;
    g_cp_receiving=s->phase==UM_READY && receiving && qbert_cp_ready==2;
    ump_poll(s, p, Now(), 7);
    /* Ring indices are atomic bytes. Keep the scanline IRQ enabled during
     * the flow update so an idle network wait cannot jitter video sync. */
    u8 free=(uart_rx_tail-uart_rx_head-1)&(UART_RX_BUFFER_SIZE-1);
    um_flow(s, !receiving || (g_cp_receiving &&
        (g_scanline<16 || g_scanline>=250 || free<=48)) ? 0 : free);
    /* At the shared baud, READY belongs only to an actively serviced receive
     * window. Leave enough time for the ESP to see it, polling continuously;
     * then stop and drain before CRC, simulation or main-loop bookkeeping. */
    if(qbert_cp_ready==2) {
        if(receiving && uart_rx_tail==uart_rx_head)QbertUartSettle();
        QbertNetPause();
    }
    while(budget-- && uart_rx_tail != uart_rx_head && p->phase != UMP_FAILED &&
          ((p->phase != UMP_ROOM && p->phase != UMP_RUN) || qbert_net.checking)) {
        QbertUartPoll();
        u8 n = um_byte(s, (u8)UartReadChar());
        if(!n) continue;
        if(qbert_net.checking && s->rx.data[0] == UM_REPLY) {
            if(n != 3 || (s->rx.data[2] & (UM_OK|UM_ERROR|UM_REPAIR)) != UM_OK) {
                Fault(n > 3 ? s->rx.data[3] : 0xe1); break;
            }
            qbert_net.checking = 0;
        } else {
            ump_accept(s, p, n);
            if(p->phase == UMP_FAILED) qbert_net.error = n > 3 ? s->rx.data[3] : 0xe2;
        }
    }
    if(qbert_cp_ready==2 || ((p->phase==UMP_ROOM || p->phase==UMP_RUN)&&!qbert_net.checking))QbertNetPause();
}
u8 QbertPackPad(u16 buttons) {
    return (!!(buttons & BTN_UP)) | (!!(buttons & BTN_DOWN) << 1) |
        (!!(buttons & BTN_LEFT) << 2) | (!!(buttons & BTN_RIGHT) << 3) |
        (!!(buttons & (BTN_A|BTN_START)) << 4) | (!!(buttons & (BTN_B|BTN_SELECT)) << 5);
}
static void ApplyPad(u8 seat, u8 b) {
    QbertSetPlayerInput(seat, b&1, b&2, b&4, b&8, b&16, b&32);
}
u8 QbertNetAdvance(u8 local_input,u8 tick_ready) {
    UnMinimal *s = &qbert_net.serial;
    UnPad *p = &qbert_net.pad;
    u8 stepped = 0;
    if(p->phase == UMP_ROOM && !qbert_net.local_mask && !s->length) {
        const u8 *r = s->rx.data;
        u32 seed = (u32)r[6] | (u32)r[7]<<8 | (u32)r[8]<<16 | (u32)r[9]<<24;
        if(r[4] != 3 || r[5] != 1 || (r[3] != 1 && r[3] != 2)) { Fault(0xe3); return 0; }
        qbert_net.local_mask = r[3];
        QbertStartNetworkGame(qbert_net.mode, seed);
        QbertNetQuiesce();
        if(!QbertCoprocBegin(1)){Fault(0xe4);return 0;}
        qbert_net.applied=1;
        return QBERT_NET_CONNECTED;
    } else if(p->phase == UMP_RUN && !qbert_net.applied) {
        ApplyPad(0, s->rx.data[3]); ApplyPad(1, s->rx.data[4]);
        QbertTick();
        qbert_net.ticks++;
        qbert_net.applied = 1;
        qbert_net.check_due = !(qbert_net.ticks & 63);
        if(qbert_net.check_due)qbert_net.hash = QbertStateHash();
        stepped = QBERT_NET_STEPPED;
        QbertNetTickApplied();
        /* Render at an idle mux boundary before requesting another grant. */
        return stepped;
    }
    if(qbert_net.checking || s->pending || s->length) return stepped;
    if(p->phase == UMP_RUN && qbert_net.check_due) {
        /* Compact CHECK uses the current grant, so no network frame counter
         * is synthesized on the AVR and retries cannot advance the game. */
        QbertNetPause();
        qbert_net.body[2] = UM_CHECK;
        memcpy(qbert_net.body + 3, &qbert_net.hash, 4);
        if(um_request(s, qbert_net.body, 4)) {
            qbert_net.check_due = 0; qbert_net.checking = 1;
        }
    } else if(tick_ready) {
        /* Request CRC generation has the same FIFO limit as RX decoding. */
        QbertNetPause();
        if(ump_exchange(s, p, qbert_net.body, &local_input)) {
            qbert_net.applied = 0;
            stepped |= QBERT_NET_REQUESTED;
        }
    }
    return stepped;
}
