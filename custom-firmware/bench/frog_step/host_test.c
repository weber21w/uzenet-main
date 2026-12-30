/* Run FrogFeast's step natively and on the firmware's own VM, side by side.
 * usage: host_test CODE.bin DATA.bin ROUNDS [FIRST_ROUND]
 * Each round: 5,600 frames (a full 90-second round and its ending), as cycles
 * of four guessed frames then a four-frame repair plus one new frame. */
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include "uzenet_coproc.h"
#include "frog_env.h"
#include "pads.h"
#include "frog_vm.h"

static uint8_t op, reply[COPROC_MAX_PAYLOAD];
static void on_reply(void *u, uint8_t o, uint8_t seq, const void *d, uint16_t n)
{ (void)u; (void)seq; op = o; if (n) memcpy(reply, d, n); }
static coproc_ctx_t ctx;
static void cmd(uint8_t o, const void *p, uint16_t n)
{
    coproc_hdr_t h = { COPROC_SYNC_MAGIC, o, 1, 0, n };
    op = 0; coproc_handle_packet(&ctx, &h, p, on_reply);
    if (op == COPROC_RSP_ERROR) { printf("command %02x failed: %u\n", o, reply[0]); exit(1); }
}
static void load(uint8_t slot, uint8_t type, const char *path)
{
    static uint8_t image[65536], b[1030];
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    uint16_t n = (uint16_t)fread(image, 1, sizeof image, f), at; fclose(f);
    for (at = 0; at < n; at += 1024) {
        uint16_t k = n - at > 1024 ? 1024 : n - at;
        coproc_cmd_arena_load_t h = { slot, type, at, n };
        memcpy(b, &h, 6); memcpy(b + 6, image + at, k); cmd(COPROC_CMD_ARENA_LOAD, b, k + 6);
    }
}
static void packed(uint8_t *o)
{ memcpy(o, &game.frogs[0], 19); memcpy(o + 19, &game.frogs[1], 19); memcpy(o + 38, game.flies, 26); }
static void run(const uint16_t p[2])
{ OldJoyVal[0] = JoyVal[0]; OldJoyVal[1] = JoyVal[1]; JoyVal[0] = p[0]; JoyVal[1] = p[1]; FrogStep(); }

static unsigned vm(int start, uint16_t seed, int back, int count, uint16_t (*pads)[2])
{
    uint8_t b[12 + 38] = {0};
    coproc_cmd_vm_step_t s = { 65535, FROG_VM_req, (uint16_t)(6 + 4 * count), FROG_VM_out, 64, (uint8_t)start, 0 };
    memcpy(b, &s, 12); b[12] = start; b[13] = back; b[14] = count; memcpy(b + 16, &seed, 2);
    memcpy(b + 18, pads, 4 * count);
    cmd(COPROC_CMD_VM_STEP, b, 12 + s.in_bytes);
    coproc_rsp_vm_result_t r; memcpy(&r, reply, 8);
    if (r.status != COPROC_VM_STATUS_YIELDED || r.out_bytes != 64) {
        printf("VM status %u fault %u after %u\n", r.status, r.fault_code, r.steps_run); exit(1); }
    return r.steps_run;
}
static void check(const char *what, unsigned round, unsigned f)
{
    uint8_t want[64]; unsigned i; packed(want);
    for (i = 0; i < 64; i++) if (want[i] != reply[8 + i]) {
        printf("%s differs: round %u frame %u byte %u\n", what, round, f, i); exit(1); }
}
int main(int argc, char **argv)
{
    static uint8_t arena[12288];
    coproc_platform_t plat = {0}; plat.cpu_mhz = 160;
    unsigned round, f, i, rounds = argc > 3 ? atoi(argv[3]) : 1, first = argc > 4 ? atoi(argv[4]) : 1, seen = 0, states = 0, ended = 0;
    unsigned lo1 = ~0u, hi1 = 0, lo5 = ~0u, hi5 = 0; unsigned long long sum1 = 0, sum5 = 0, n1 = 0, n5 = 0;
    coproc_ctx_init(&ctx, &plat, arena, sizeof arena);
    load(0, COPROC_BUF_VM_CODE, argv[1]); load(1, COPROC_BUF_VM_DATA, argv[2]);
    coproc_cmd_vm_config_t c = { 0, 1, FROG_VM_ENTRY_main, FROG_VM_STACK_TOP, 0 };
    cmd(COPROC_CMD_VM_CONFIG, &c, sizeof c);
    for (round = first; round < first + rounds; round++) {
        uint16_t seed = (uint16_t)(round * 40503u), t[5][2], guess[2];
        FrogState saved, truth;
        memset(&game, 0, sizeof game); prng_state = seed; FF_UZENET_START(); ResetLogic(); TimeSeconds = 90;
        truth = game;
        vm(1, seed, 0, 0, t); check("start", round, 0); pads_start(seed);
        for (f = 0; f < 5600; f += 5) {
            saved = game; memcpy(guess, game.joy, 4);
            for (i = 0; i < 5; i++) pads_next(t[i]);
            for (i = 0; i < 4; i++) {          /* player 2 is a guess: the last known pad */
                uint16_t g[1][2] = { { t[i][0], guess[1] } };
                run(g[0]); unsigned s = vm(0, 0, 0, 1, g); check("step", round, f + i);
                if (!game.ended) { sum1 += s; n1++; if (s < lo1) lo1 = s; if (s > hi1) hi1 = s; }
            }
            game = saved; for (i = 0; i < 5; i++) run(t[i]);
            unsigned s = vm(0, 0, 4, 5, t); check("repair", round, f);
            if (!game.ended) { sum5 += s; n5++; if (s < lo5) lo5 = s; if (s > hi5) hi5 = s; }
            FrogState after = game;            /* the same as never having guessed */
            game = truth; for (i = 0; i < 5; i++) run(t[i]); truth = game;
            if (memcmp(&truth, &after, sizeof truth)) { printf("rollback differs\n"); return 1; }
            for (i = 0; i < 2; i++) { states |= Frogs[i].State; seen |= (Frogs[i].Score > 0) << i; }
            ended |= 1u << (game.ended & 15);
        }
    }
    printf("rounds %u-%u: every state identical\n", first, first + rounds - 1);
    printf("instructions, 1 step: min %u avg %llu max %u\n", lo1, sum1 / n1, hi1);
    printf("instructions, repair of 4 + 1 step: min %u avg %llu max %u\n", lo5, sum5 / n5, hi5);
    printf("coverage: frog states %04x, scorers %x, endings %04x\n", states, seen, ended);
    return 0;
}
