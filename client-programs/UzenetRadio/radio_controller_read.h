#ifndef RADIO_CONTROLLER_READ_H
#define RADIO_CONTROLLER_READ_H

/* Hyperkin M07208 measurements at 28.636 MHz:
 * https://uzebox.org/forums/viewtopic.php?p=41898
 * >=160 cycles latch-to-read, >=210 clock-high, >=450 between bytes.
 * Keep the 12 us latch, 6 us settling and 16 us byte gaps. Use 12 us for
 * clock-high, conservatively covering UzeVBP's 34 iterations of two LPMs
 * plus loop overhead (about 306 cycles, rather than just 34 * 200 ns).
 * Keep interrupts enabled; no callback may touch this bus.
 * Sample before the rising edge (which advances the controller's bit).
 */

#ifdef __AVR__
/* Critical timing/GPIO primitives live in radio_controller.s. */
void radio_controller_wait(uint16_t cycles);
uint8_t radio_controller_sample(void);
#else
/* Host reference for the linked assembly's conservative timer arithmetic. */
static void radio_controller_wait(uint16_t cycles)
{
    uint8_t last = RADIO_CONTROLLER_CLOCK();
    /* One bounded work batch per wait, with bus ownership held. Audio-bank
     * service and UART parsing may extend the wait. At most one completed AUDIO
     * packet is decoded per controller transaction; other callbacks and input
     * remain deferred. None of this work touches latch/clock. */
    radio_controller_idle();
    do{
        const uint8_t now = RADIO_CONTROLLER_CLOCK();
        uint8_t elapsed = (uint8_t)(now - last);
        last = now;
        /* Assembly executes at least eight cycles between samples. */
        if(elapsed < 8u) elapsed = 8u;
        if(elapsed >= cycles) break;
        cycles -= elapsed;
    }while(cycles);
    /* An interrupt/task spanning a full 256-clock wrap is undercounted.
     * That can only lengthen the wait, never violate its minimum. */
}

static uint8_t radio_controller_sample(void)
{
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
    WaitUs(1u);
    const uint8_t pins = JOYPAD_IN_PORT;
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    return pins;
}
#endif

static void radio_read_standard(uint16_t value[2])
{
    value[0]=value[1]=0u;
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    radio_controller_wait(344u); /* ceil(12 us * 28.63636 MHz) */
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    radio_controller_wait(172u);
    for(uint8_t i = 0u; i < 16u; ++i){
        const uint8_t pins=radio_controller_sample();
        value[0] >>= 1;value[1] >>= 1;
        if((pins & _BV(JOYPAD_DATA1_PIN)) == 0u) value[0] |= 0x8000u;
        if((pins & _BV(JOYPAD_DATA2_PIN)) == 0u) value[1] |= 0x8000u;
        radio_controller_wait((i & 7u) == 7u ? 459u : 344u);
    }
    if(value[0] == (BTN_START | BTN_SELECT | BTN_Y | BTN_B) ||
       value[1] == (BTN_START | BTN_SELECT | BTN_Y | BTN_B)) SoftReset();
}

static void radio_read_mouse_extended(uint16_t value[2])
{
    value[0]=value[1]=0u;
    /* Standard read already waited across the byte-2/byte-3 boundary. */
    for(uint8_t i = 0u; i < 16u; ++i){
        const uint8_t pins=radio_controller_sample();
        value[0] <<= 1;value[1] <<= 1;
        if((pins & _BV(JOYPAD_DATA1_PIN)) == 0u) value[0] |= 1u;
        if((pins & _BV(JOYPAD_DATA2_PIN)) == 0u) value[1] |= 1u;
        radio_controller_wait((i & 7u) == 7u ? 459u : 344u);
    }
}

static void radio_read_controllers(uint16_t standard[2],uint16_t extended[2])
{
    radio_read_standard(standard);
    /* Always clock both complete SNES mouse packets. Ordinary pads simply
     * supply unused extension bits; identification still separates buttons. */
    radio_read_mouse_extended(extended);
}

#endif
