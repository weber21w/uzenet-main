#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "transfer_queue.h"

static unsigned word(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static unsigned dword(const unsigned char *p) { return word(p) | word(p + 2) << 16; }

int main(int argc, char **argv)
{
    if (argc != 2 && argc != 3) return 2;
    FILE *f = fopen(argv[1], "rb");
    unsigned char magic[8], before[32], after[20];
    if (!f || fread(magic, 1, 8, f) != 8 || memcmp(magic, "NH94DMA1", 8)) return 2;
    FILE *timing = NULL;
    unsigned timing_count = 0, clock_errors = 0, latency_cases = 0;
    if (argc == 3) {
        unsigned char count[4];
        timing = fopen(argv[2], "rb");
        if (!timing || fread(magic, 1, 8, timing) != 8 || memcmp(magic, "NH94DMC1", 8) ||
            fread(count, 1, 4, timing) != 4) return 2;
        timing_count = dword(count);
    }
    unsigned cases = 0, errors = 0, blocked = 0, palettes = 0;
    unsigned oam_sent = 0, oam_deferred = 0, old_oam_mismatches = 0;
    unsigned wraps = 0, types[256] = {0};
    for (;;) {
        size_t got = fread(before, 1, 32, f);
        if (!got) break;
        if (got != 32) return 2;
        unsigned n = dword(before + 28);
        nhl_transfer_item items[128];
        if (n > 127) return 2;
        for (unsigned i = 0; i < n; i++) {
            unsigned char row[4];
            if (fread(row, 1, 4, f) != 4 || word(row) > 255) return 2;
            items[i].type = (uint8_t)word(row);
            items[i].length = (uint16_t)word(row + 2);
            types[items[i].type]++;
        }
        if (fread(after, 1, 20, f) != 20) return 2;
        nhl_transfer_state state = {
            (uint16_t)dword(before + 4), (uint16_t)dword(before + 8),
            (uint16_t)dword(before + 12), (uint16_t)dword(before + 16),
            (uint8_t)dword(before + 20)
        };
        unsigned was_ready = state.oam_ready;
        unsigned old_head = state.head;
        nhl_transfer_result result;
        int rc = nhl_transfer_drain(&state, items, n, &result);
        unsigned wrong = rc || state.head != dword(after) ||
            state.budget != dword(after + 4) || state.palette_length != dword(after + 8) ||
            state.oam_ready != dword(after + 12);
        if (wrong && errors < 5)
            fprintf(stderr, "case%u frame%u head%u/%u budget%u/%u palette%u/%u ready%u/%u rc%d\n",
                    cases, dword(before), state.head, dword(after), state.budget,
                    dword(after + 4), state.palette_length, dword(after + 8),
                    state.oam_ready, dword(after + 12), rc);
        errors += wrong;
        if (rc) return 2;
        if (timing) {
            unsigned char row[12];
            if (fread(row, 1, 12, timing) != 12) return 2;
            unsigned raster = dword(before + 24);
            nhl_transfer_clock clock = {
                (uint16_t)(raster / 1364), (uint16_t)(raster % 1364),
                (uint16_t)word(row), (uint8_t)word(row + 2)
            };
            uint32_t elapsed = 0;
            int clock_rc = result.clock_supported ?
                nhl_transfer_advance(&clock, result.work_cycles, &elapsed) : -1;
            unsigned clock_wrong = clock_rc ||
                (uint32_t)clock.scanline * 1364 + clock.hcycle != dword(after + 16) ||
                clock.refresh_pos != word(row + 4) || clock.field_bit != word(row + 6) ||
                elapsed != dword(row + 8);
            if (clock_wrong && clock_errors < 5)
                fprintf(stderr, "clock case%u frame%u raster%u/%u elapsed%u/%u work%u rc%d\n",
                        cases, dword(before), (unsigned)clock.scanline * 1364 + clock.hcycle,
                        dword(after + 16), (unsigned)elapsed, dword(row + 8),
                        (unsigned)result.work_cycles, clock_rc);
            clock_errors += clock_wrong;
            latency_cases++;
        }
        cases++;
        blocked += result.blocked != 0;
        palettes += result.palette_programmed_bytes != 0;
        oam_sent += result.oam_sent != 0;
        oam_deferred += was_ready && state.oam_ready;
        /* The old draft clears a ready OAM buffer before queue budgeting. */
        old_oam_mismatches += was_ready && dword(after + 12);
        wraps += result.entries_consumed && state.head < old_head;
    }
    if (ferror(f) || !feof(f)) return 2;
    fclose(f);
    if (timing) {
        if (latency_cases != timing_count || fgetc(timing) != EOF) return 2;
        fclose(timing);
    }
    printf("{\"passed\":%s,\"cases\":%u,\"state_mismatches\":%u,"
           "\"budget_blocked\":%u,\"palette_transfers\":%u,\"oam_sent\":%u,"
           "\"oam_deferred\":%u,\"old_oam_order_mismatches\":%u,\"ring_wraps\":%u,\"observed_types\":[",
           cases && !errors && !clock_errors ? "true" : "false", cases, errors, blocked, palettes,
           oam_sent, oam_deferred, old_oam_mismatches, wraps);
    unsigned first = 1;
    for (unsigned i = 0; i < 256; i++) if (types[i]) {
        printf("%s{\"type\":%u,\"entries\":%u}", first ? "" : ",", i, types[i]);
        first = 0;
    }
    printf("],\"latency_cases\":%u,\"clock_mismatches\":%u}\n", latency_cases, clock_errors);
    return cases && !errors && !clock_errors ? 0 : 1;
}
