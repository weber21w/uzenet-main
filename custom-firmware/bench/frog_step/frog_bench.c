/* FROG STEP BENCHMARK: FrogFeast's game step on the ATmega and on the ESP.
 *
 * Both sides play the same game with the same buttons, as an online match with
 * a four-frame delay would: four guessed frames, then one repair (go back four
 * frames, replay them with the real buttons, and run the new frame). Every
 * resulting state is compared. The ATmega side includes FrogFeast's own
 * SPI RAM history; the ESP keeps its history in its own memory.
 *
 * The picture goes black while measuring: interrupts are off, so that nothing
 * else is counted in the times. */
#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdbool.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>

#define FROG_SPI
#include "frog_env.h"
#include "pads.h"
#include "frog_vm.h"
#include "rom_data.inc"
#include "un_coproc_avr.h"
#include "un_coproc_boot.h"

typedef char state_is_64_bytes[sizeof(FrogState) == 64 ? 1 : -1];
typedef char screen_is_30_wide[SCREEN_TILES_H == 30 && TILE_WIDTH == 8 ? 1 : -1];

#define CYCLES 240            /* per test: 240 * 5 frames, 20 seconds of play */
#define LIMIT_TICKS 14318UL   /* 4 ms */
#define TIMEOUT_TICKS 357955UL /* 100 ms */

typedef struct { uint32_t sum, max; } stat_t;
typedef struct {
    stat_t one, repair, one_wait, repair_wait;
    uint32_t one_instructions, repair_instructions, ones, repairs, slow, errors;
    uint8_t open_error, last_error; /* last_error: see fail() */
} link_t;
static stat_t avr_one, avr_repair;
static uint32_t avr_save, avr_ones, avr_repairs, mismatches, states;
static link_t links[2];
static uint8_t have_spi_ram;
static uint16_t rounds;
static FrogState spare[8];    /* only used without SPI RAM */

/* ---- clock: Timer 1 at 28.63636 MHz / 8, 0.2794 us a tick ---- */
static uint16_t clock_high;
static uint32_t clock_now(void)
{
    uint16_t low = TCNT1;
    if (TIFR1 & _BV(TOV1)) { TIFR1 = _BV(TOV1); clock_high++; low = TCNT1; }
    return ((uint32_t)clock_high << 16) | low;
}
static void add(stat_t *s, uint32_t ticks)
{
    s->sum += ticks;
    if (ticks > s->max) s->max = ticks;
}

/* ---- link ---- */
static uint8_t reply[8 + 64];

/* Why a request failed: 1 no reply, 2 bad or cut-off reply (+16 if the ATmega
 * lost a byte), 3 the bytecode stopped. */
static uint8_t failure;
static bool fail(uint8_t why) { failure = why; return false; }

static uint8_t lost;
static bool byte_in(uint8_t *b)
{
    uint16_t spins = 0;
    uint8_t status;
    while (!((status = UCSR0A) & _BV(RXC0))) if (!++spins) return false;
    *b = UDR0;
    if (status & (_BV(DOR0) | _BV(FE0))) lost = 16;
    return true;
}
/* Wait for one reply; its payload goes to reply[]. 0 on failure, else opcode.
 * At 3.58M a byte takes 80 cycles and the ATmega holds two, so take the first
 * one before anything else. first_at is when it came. */
static uint32_t first_at;
static uint8_t reply_bytes;
static uint8_t receive(void)
{
    uint8_t sync, op, n, b, i;
    uint32_t start = clock_now();
    lost = 0;
    while (!(UCSR0A & _BV(RXC0)))
        if (clock_now() - start > TIMEOUT_TICKS) { failure = 1; return 0; }
    sync = UDR0;
    first_at = clock_now();
    failure = 2;
    if (!byte_in(&op)) return 0;
    if (sync == COPROC_SYNC_SHORT) {
        if (!byte_in(&n)) return 0;
    } else if (sync != COPROC_SYNC_MAGIC || !byte_in(&b) || !byte_in(&b) || !byte_in(&n) || !byte_in(&b))
        return 0;
    if (n > sizeof reply) return 0;
    for (i = 0; i < n; i++) if (!byte_in(&reply[i])) return 0;
    reply_bytes = n;
    return lost ? 0 : op;
}
static void header(uint8_t op, uint16_t n)
{
    ucp_boot_tx_u8(COPROC_SYNC_MAGIC); ucp_boot_tx_u8(op); ucp_boot_tx_u8(1);
    ucp_boot_tx_u8(COPROC_FLAG_NO_CRC); ucp_boot_tx_u8((uint8_t)n); ucp_boot_tx_u8((uint8_t)(n >> 8));
}
static bool load(uint8_t slot, uint8_t type, const uint8_t *image, uint16_t bytes)
{
    uint16_t at = 0, i;
    while (at < bytes) {
        uint16_t n = bytes - at > 512 ? 512 : bytes - at;
        coproc_cmd_arena_load_t h = { slot, type, at, bytes };
        header(COPROC_CMD_ARENA_LOAD, sizeof h + n);
        for (i = 0; i < sizeof h; i++) ucp_boot_tx_u8(((uint8_t *)&h)[i]);
        for (i = 0; i < n; i++) ucp_boot_tx_u8(pgm_read_byte(image + at + i));
        if (receive() != COPROC_RSP_ACK) return false;
        at += n;
    }
    return true;
}
static uint8_t open_link(uint8_t fast)
{
    coproc_cmd_vm_config_t c = { 0, 1, FROG_VM_ENTRY_main, FROG_VM_STACK_TOP, 0 };
    uint8_t rc, i;
    uint8_t flags = COPROC_OPEN_FLAG_AUTO_BORROW;
    rc = fast ? ucp_boot_open(UCP_BAUD_3580K, 11, 13, flags, 0) : ucp_boot_open(UCP_BAUD_1790K, 11, 13, flags, 0);
    if (rc) return rc;
    if (!load(0, COPROC_BUF_VM_CODE, vm_code, sizeof vm_code)) return 5;
    if (!load(1, COPROC_BUF_VM_DATA, vm_data, sizeof vm_data)) return 6;
    header(COPROC_CMD_VM_CONFIG, sizeof c);
    for (i = 0; i < sizeof c; i++) ucp_boot_tx_u8(((uint8_t *)&c)[i]);
    return receive() == COPROC_RSP_ACK ? 0 : 7;
}

/* One VM_STEP. Times: all of it, and the part spent waiting for the ESP. */
static uint32_t took, waited;
static uint16_t instructions;
static bool esp_step(uint8_t start, uint16_t seed, uint8_t back, uint8_t count, uint16_t (*pads)[2])
{
    struct { coproc_cmd_vm_step_t s; uint8_t start, back, count, zero; uint16_t seed, pads[5][2]; } m;
    uint8_t n = (uint8_t)(18 + 4 * count), i;
    uint32_t t0, t1;
    coproc_rsp_vm_result_t r;
    m.s.fuel_limit = 65535; m.s.in_offset = FROG_VM_req; m.s.in_bytes = (uint16_t)(n - 12);
    m.s.out_offset = FROG_VM_out; m.s.out_bytes = 64; m.s.reset_pc = start; m.s.reserved = 0;
    m.start = start; m.back = back; m.count = count; m.zero = 0; m.seed = seed;
    memcpy(m.pads, pads, 4 * count);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    t0 = clock_now();
    ucp_boot_tx_u8(COPROC_SYNC_SHORT); ucp_boot_tx_u8(COPROC_CMD_VM_STEP); ucp_boot_tx_u8(n);
    for (i = 0; i < n; i++) ucp_boot_tx_u8(((uint8_t *)&m)[i]);
    t1 = clock_now();
    if (receive() != COPROC_RSP_VM_RESULT || reply_bytes != sizeof reply) return fail(failure + lost);
    took = clock_now() - t0; waited = first_at - t1;
    memcpy(&r, reply, sizeof r);
    instructions = r.steps_run;
    return r.status == COPROC_VM_STATUS_YIELDED && r.out_bytes == 64 ? true : fail(3);
}

/* ---- the same work on the ATmega ---- */
static void save(uint16_t frame)
{
    if (have_spi_ram) FrogSave(frame); else memcpy(&spare[frame & 7], &game, sizeof game);
}
static void avr_run(uint16_t *frame, uint8_t back, uint8_t count, uint16_t (*pads)[2])
{
    uint8_t i;
    if (back) {
        *frame -= back;
        if (have_spi_ram) FrogRestore(*frame); else memcpy(&game, &spare[*frame & 7], sizeof game);
    }
    for (i = 0; i < count; i++) {
        OldJoyVal[0] = JoyVal[0]; OldJoyVal[1] = JoyVal[1];
        JoyVal[0] = pads[i][0]; JoyVal[1] = pads[i][1];
        FrogStep();
        ++*frame;
        save(*frame);
    }
}
static void compare(void)
{
    states++;
    if (memcmp(&game, reply + 8, 64)) mismatches++;
}

static void measure(uint8_t fast)
{
    link_t *l = &links[fast];
    uint16_t seed = (uint16_t)(++rounds * 40503u), frame = 0, c;
    uint16_t pads[5][2], guess;
    uint32_t t;
    uint8_t i;

    l->open_error = open_link(fast);
    if (l->open_error) return;
    memset(&game, 0, sizeof game); prng_state = seed; FF_UZENET_START(); ResetLogic(); TimeSeconds = 90;
    t = clock_now(); save(0); avr_save = clock_now() - t;
    pads_start(seed);
    if (!esp_step(1, seed, 0, 0, pads)) { l->errors++; l->last_error = failure; return; }
    compare();
    for (c = 0; c < CYCLES; c++) {
        guess = JoyVal[1];
        for (i = 0; i < 5; i++) pads_next(pads[i]);
        for (i = 0; i < 4; i++) {
            uint16_t g[1][2];
            g[0][0] = pads[i][0]; g[0][1] = guess;
            t = clock_now(); avr_run(&frame, 0, 1, g); add(&avr_one, clock_now() - t); avr_ones++;
            if (!esp_step(0, 0, 0, 1, g)) { l->errors++; l->last_error = failure; return; }
            add(&l->one, took); add(&l->one_wait, waited); l->ones++; l->one_instructions += instructions;
            compare();
        }
        t = clock_now(); avr_run(&frame, 4, 5, pads); add(&avr_repair, clock_now() - t); avr_repairs++;
        if (!esp_step(0, 0, 4, 5, pads)) { l->errors++; l->last_error = failure; return; }
        add(&l->repair, took); add(&l->repair_wait, waited); l->repairs++; l->repair_instructions += instructions;
        if (took > LIMIT_TICKS) l->slow++;
        compare();
    }
}
/* Borrow Timer 1 from the video kernel for one test. */
static void test(uint8_t fast)
{
    uint8_t sreg = SREG, a, b, mask;
    cli();
    a = TCCR1A; b = TCCR1B; mask = TIMSK1;
    TIMSK1 = 0; TCCR1A = 0; TCCR1B = _BV(CS11); TCNT1 = 0; TIFR1 = _BV(TOV1); clock_high = 0;
    measure(fast);
    TCCR1B = 0; TCNT1 = 0; TIFR1 = 0xff; TCCR1A = a; TIMSK1 = mask; TCCR1B = b;
    SREG = sreg;
}

/* ---- results ---- */
static uint32_t us(uint32_t ticks) { return (ticks * 143UL + 256) >> 9; } /* 0.27936 */
static uint32_t average_us(const stat_t *s, uint32_t n) { return n ? us(s->sum / n) : 0; }
/* The kernel's PrintLong blanks ten columns, which is too wide here. */
static void number(uint8_t right, uint8_t y, uint32_t v)
{
    do { PrintChar(right--, y, (char)('0' + v % 10)); v /= 10; } while (v);
}
static void row(uint8_t y, const char *name, const stat_t *s, uint32_t n)
{
    Print(1, y, name);
    number(20, y, average_us(s, n));
    number(27, y, us(s->max));
}
static void show(void)
{
    uint8_t i;
    ClearVram();
    Print(4, 1, PSTR("FROG STEP BENCHMARK"));
    Print(18, 3, PSTR("AVG")); Print(25, 3, PSTR("MAX"));
    Print(1, 3, PSTR("MICROSECONDS"));
    Print(0, 5, have_spi_ram ? PSTR("ATMEGA") : PSTR("ATMEGA (NO SPI RAM)"));
    if (have_spi_ram) { Print(8, 5, PSTR("(EACH SAVE")); number(20, 5, us(avr_save)); PrintChar(21, 5, ')'); }
    row(6, PSTR("NEW FRAME"), &avr_one, avr_ones);
    row(7, PSTR("REPAIR 4+1"), &avr_repair, avr_repairs);
    for (i = 0; i < 2; i++) {
        link_t *l = &links[i];
        uint8_t y = 9 + 7 * i;
        Print(0, y, i ? PSTR("ESP AT 3.58M") : PSTR("ESP AT 1.79M"));
        if (l->open_error) { Print(14, y, PSTR("OPEN ERROR")); number(27, y, l->open_error); }
        row(y + 1, PSTR("NEW FRAME"), &l->one, l->ones);
        row(y + 2, PSTR(" WAITING"), &l->one_wait, l->ones);
        row(y + 3, PSTR("REPAIR 4+1"), &l->repair, l->repairs);
        row(y + 4, PSTR(" WAITING"), &l->repair_wait, l->repairs);
        Print(1, y + 5, PSTR("OVER 4MS"));
        number(13, y + 5, l->slow);
        Print(15, y + 5, PSTR("NS/INST"));
        if (l->errors) { Print(14, y, PSTR("LOST")); number(22, y, l->errors); number(27, y, l->last_error); }
        if (l->ones && l->repairs) {
            /* The slope between short and long runs leaves out fixed costs. */
            uint32_t dt = l->repair_wait.sum / l->repairs - l->one_wait.sum / l->ones;
            uint32_t di = l->repair_instructions / l->repairs - l->one_instructions / l->ones;
            if (di) number(27, y + 5, (dt * 2794UL / di + 5) / 10);
        }
    }
    Print(0, 23, PSTR("STATES CHECKED")); number(27, 23, states);
    Print(0, 24, PSTR("MISMATCHES")); number(27, 24, mismatches);
    Print(0, 25, PSTR("LINK ERRORS")); number(27, 25, links[0].errors + links[1].errors);
    Print(0, 26, PSTR("HOLD START TO CLEAR"));
}

int main(void)
{
    uint8_t fast = 0;
    SetTileTable((const char *)font_tiles);
    SetFontTilesIndex(0);
    ClearVram();
    Print(4, 1, PSTR("FROG STEP BENCHMARK"));
    Print(1, 4, PSTR("THE SCREEN GOES BLACK FOR"));
    Print(1, 5, PSTR("A FEW SECONDS IN EACH TEST"));
    have_spi_ram = FrogRollbackInit();
    WaitVsync(180);
    for (;;) {
        test(fast);
        fast ^= 1;
        WaitVsync(2);
        show();
        WaitVsync(240);
        if (ReadJoypad(0) & BTN_START) {
            memset(links, 0, sizeof links);
            memset(&avr_one, 0, sizeof avr_one); memset(&avr_repair, 0, sizeof avr_repair);
            avr_ones = avr_repairs = mismatches = states = 0;
        }
    }
}
