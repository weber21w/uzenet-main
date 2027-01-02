#include "transfer_queue.h"

/* Numeric NMI_HookReturn/NMI_SendOAM behavior, following the user-supplied
 * original and iDNi Studios' MIT C transcription. See ../../ATTRIBUTIONS.md.
 * No graphics or audio payload is present. */

int nhl_transfer_drain(nhl_transfer_state *state,
                       const nhl_transfer_item *items, unsigned count,
                       nhl_transfer_result *result)
{
    if (!state || !result || (count && !items) || count > 127 ||
        state->head > 0x3ff || state->tail > 0x3ff ||
        (state->head & 7) || (state->tail & 7) ||
        count != (((unsigned)state->tail - state->head) & 0x3ff) / 8)
        return -1;

    *result = (nhl_transfer_result){0};
    result->clock_supported = 1;
    /* Uncontended master-cycle work between the two reference boundaries.
     * Periodic refresh stalls are added separately by nhl_transfer_advance. */
    result->work_cycles = 1736;
    if (state->palette_length) {
        /* Match the original unsigned subtract and its borrow, including wrap. */
        uint32_t difference = (uint32_t)state->budget - state->palette_length;
        state->budget = (uint16_t)(difference - 0x48 - (difference >> 31));
        result->palette_programmed_bytes = state->palette_length;
        result->work_cycles += 486u + ((uint32_t)state->palette_length << 3);
        state->palette_length = 0;
    }

    for (unsigned i = 0; i < count; i++) {
        const nhl_transfer_item *item = &items[i];
        uint16_t overhead;
        unsigned immediate = item->type == 0xfe || item->type == 0xff;
        if (!(item->type & 0x80)) overhead = 0x66;
        else if (immediate) overhead = 0x5c;
        else if (item->type == 0xfd) overhead = 0x78;
        else if (item->type == 0xfc) overhead = 0x79;
        else overhead = 0x7d;

        if (state->budget < overhead ||
            (!immediate && (uint16_t)(state->budget - overhead) < item->length)) {
            uint16_t failed_work = !(item->type & 0x80) ? 110 : immediate ? 66 :
                item->type == 0xfd ? 134 : item->type == 0xfc ? 200 :
                item->type == 0xfb ? 212 : 242;
            result->work_cycles += failed_work;
            if (state->budget >= overhead) result->work_cycles += 52;
            result->blocked = 1;
            return 0; /* OAM is skipped when a pending entry cannot fit. */
        }
        state->budget = (uint16_t)(state->budget - overhead);
        result->work_cycles += !(item->type & 0x80) ? 748 : immediate ? 614 :
            item->type == 0xfd ? 832 : item->type == 0xfc ? 838 :
            item->type == 0xfb ? 892 : 862;
        if (immediate) {
            result->immediate_entries++;
        } else {
            state->budget = (uint16_t)(state->budget - item->length);
            result->queued_programmed_bytes += item->length;
            result->work_cycles += (uint32_t)item->length << 3;
            if (!item->length) result->clock_supported = 0;
        }
        state->head = (uint16_t)((state->head + 8) & 0x3ff);
        result->entries_consumed++;
    }
    if (state->budget < 0x26e) {
        result->work_cycles -= 56;
    } else if (state->oam_ready) {
        state->oam_ready = 0;
        result->oam_sent = 1;
        result->work_cycles += 4696;
        /* Original NMI_SendOAM does not update DMABudget after its final DMA. */
    }
    return 0;
}

int nhl_transfer_advance(nhl_transfer_clock *clock, uint32_t work,
                         uint32_t *elapsed_cycles)
{
    if (!clock || !elapsed_cycles || clock->scanline >= 262 || clock->field_bit > 1 ||
        (clock->refresh_pos != 534 && clock->refresh_pos != 538) ||
        clock->hcycle >= (clock->field_bit && clock->scanline == 240 ? 1360 : 1364))
        return -1;
    /* Bound work by the supported queue's maximum numeric workload. This also
     * keeps elapsed arithmetic in range for all results produced by drain. */
    if (work > 65535ul * 16ul + 127ul * 892ul + 1736ul + 486ul + 4696ul + 294ul)
        return -1;
    uint32_t elapsed = 0;
    while (work) {
        uint16_t width = clock->field_bit && clock->scanline == 240 ? 1360 : 1364;
        uint16_t edge = clock->hcycle < clock->refresh_pos ? clock->refresh_pos : width;
        uint16_t distance = (uint16_t)(edge - clock->hcycle);
        if (work < distance) {
            clock->hcycle += (uint16_t)work;
            elapsed += work;
            break;
        }
        work -= distance;
        elapsed += distance;
        clock->hcycle = edge;
        if (edge == clock->refresh_pos) {
            clock->hcycle += 40;
            elapsed += 40;
        } else {
            clock->hcycle = 0;
            clock->scanline++;
            if (clock->scanline == 262) {
                clock->scanline = 0;
                clock->field_bit ^= 1;
            }
            if (!(clock->field_bit && clock->scanline == 240))
                clock->refresh_pos = (uint16_t)(1072 - clock->refresh_pos);
        }
    }
    *elapsed_cycles = elapsed;
    return 0;
}
