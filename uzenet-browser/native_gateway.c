#include "native_gateway.h"
#include <string.h>
#include <openssl/crypto.h>
#include <openssl/hmac.h>

int gateway_control(struct packet_gateway *g, const uint8_t *p, size_t n)
{
    if (g->requested || n != 25 || p[0] != 0x79 || p[1] < 6 || p[1] > 11)
        return 0;
    if (p[1] == 11) {
        if (p[18] != 1 || p[19] != 4 || p[20] != 34) return 0;
    } else if (p[1] == 10) {
        if (p[18] != 1 || p[19] != 4 || p[20] < 49 || p[20] > 52) return 0;
    } else if (p[1] == 8) {
        if (p[18] != 1 || p[19] != 4 || p[20] != 33) return 0;
    } else if (p[1] == 9) {
        if (p[18] != 1 || !((p[19] == 2 && p[20] == 17) ||
            (p[19] == 4 && p[20] >= 17 && p[20] <= 20))) return 0;
    } else if (p[18] > p[19] || p[19] < 2 || p[19] > 4 ||
               (p[20] != 1 && p[20] != 2 && p[20] != 3 && p[20] != 4 && p[20] != 129 && p[20] != 130 && p[20] != 131 && p[20] != 132) ||
               (p[1] == 7) != !!(p[20] & 128)) return 0;
    memcpy(g->request, p, n);
    g->requested = 1;
    return 1;
}

int gateway_ticket(struct packet_gateway *g, const uint8_t *p, size_t n)
{
    if (!g->requested || n != 68 || memcmp(p, "UNCT", 4) ||
        p[4] != g->request[1] || memcmp(p + 6, g->request + 21, 4)) return 0;
    memcpy(g->ticket, p, n);
    g->keyed = !p[5];
    return 1;
}

int gateway_recovery(const struct packet_gateway *g)
{
    return g->keyed && g->ticket[4]==8 && !memcmp(g->request+2,"RCF1SNP2",8) &&
        g->request[14]=='R' && g->request[15]=='C' && g->request[16]==1 && !g->request[17];
}

static int gateway_packet_v3(const struct packet_gateway *g, uint8_t *p, size_t n, int outgoing)
{
    uint8_t signed_bytes[257], digest[EVP_MAX_MD_SIZE], zero[16] = {0};
    unsigned int digest_size;
    if (!g->keyed || n < 28 || n > 256 || (p[0] & 0xC0u) != 0xC0u) return 0;
    unsigned flags = p[0] & 0x0Fu;
    unsigned peer = (p[0] >> 4) & 3u;
    if ((flags & 0x02u) || (!!(flags & 0x01u) != !outgoing)) return 0;
    if ((flags & 0x04u) && (flags & 0x08u)) return 0;
    if (p[1] & 0xFEu) return 0;
    if (peer != g->ticket[22] || memcmp(p + 2, g->ticket + 10, 4)) return 0;
    if (!(p[6] | p[7] | p[8] | p[9])) return 0;

    unsigned lobby = g->ticket[4] >= 8;
    unsigned dropin = g->ticket[4] == 9;
    unsigned recovery = gateway_recovery(g);
    unsigned arena_ok = !outgoing && g->ticket[4] == 8 &&
        !memcmp(g->request + 2, "JNBBOT01", 8) && g->request[10] == 76 &&
        !(g->request[11] | g->request[12] | g->request[13]) && g->request[14] == 'J' &&
        g->request[15] == 'B' && g->request[16] == 2 && !g->request[17] &&
        g->request[18] == 1 && g->request[19] == 4 && g->request[20] == 33;
    unsigned width = g->ticket[25];
    unsigned voice_only = (flags & 0x08u) != 0;
    unsigned oob = (flags & 0x04u) != 0;

    unsigned spectator = !g->ticket[23];
    if (outgoing && spectator && (voice_only || oob)) return 0;
    size_t pos = 10, body = n - 16;
    int has_primary = 0, has_voice = 0;
    while (pos < body) {
        if (pos + 2 > body) return 0;
        unsigned rt = p[pos], rl = p[pos + 1];
        pos += 2;
        if (pos + rl > body) return 0;
        const uint8_t *d = p + pos;
        pos += rl;
        if (rt == 0x30u) {
            if ((outgoing && spectator) || has_voice || oob || rl < 7 || rl > 151) return 0;
            has_voice = 1;
            continue;
        }
        if (voice_only || has_primary) return 0;
        has_primary = 1;
        if (oob) {
            if (rt == 0x20u) { if (rl < 13 || rl > 37) return 0; }
            else if (rt == 0x21u) { if (rl != 13) return 0; }
            else return 0;
        } else if (outgoing) {
            if (rt == 0x01u) { if (rl != 1 || d[0] != width) return 0; }
            else if (rt == 0x03u) { if (rl != 8) return 0; }
            else if (rt == 0x06u || rt == 0x07u) { if (rl != 0) return 0; }
            else if (rt == 0x13u) { if (rl != 4) return 0; }
            else if (spectator) return 0;
            else if (rt == 0x10u) {
                if (rl < 14 || rl > 38) return 0;
                unsigned w = d[5], stride = (width > 2) ? 16u : 8u;
                if ((w & 63u) != width || rl != 6u + stride * (1u + (w >> 6))) return 0;
                if ((w >> 6) && g->ticket[4] != 7) return 0;
            }
            else if (rt == 0x14u) { if (rl != 4) return 0; }
            else if (rt == 0x16u || rt == 0x17u) { if (rl != 13) return 0; }
            else if (rt == 0x22u) { if (!lobby || dropin || rl != 12) return 0; }
            else if (rt == 0x24u) { if (!dropin || rl != 5) return 0; }
            else if (rt == 0x25u) { if (!recovery || rl != 8) return 0; }
            else return 0;
        } else {
            if (rt == 0x02u) { if (rl != 8) return 0; }
            else if (rt == 0x04u || rt == 0x05u || rt == 0x08u) { if (rl != 0) return 0; }
            else if (rt == 0x09u) { if (rl != 5) return 0; }
            else if (rt == 0x12u) {
                if (rl < 14 || rl > 38) return 0;
                unsigned w = d[5], stride = (width > 2) ? 16u : 8u;
                if ((w & 63u) != width || rl != 6u + stride * (1u + (w >> 6))) return 0;
                if ((w >> 6) && g->ticket[4] != 7) return 0;
            }
            else if (rt == 0x15u) { if (rl != 4) return 0; }
            else if (rt == 0x16u || rt == 0x17u) { if (rl != 13) return 0; }
            else if (rt == 0x23u) { if (!lobby || rl != 12) return 0; }
            else if (rt == 0x26u) { if (!recovery || rl != 8) return 0; }
            else if (rt == 0x27u) { if (!arena_ok || rl != 20) return 0; }
            else return 0;
        }
    }
    if (voice_only) {
        if (!has_voice || has_primary) return 0;
    } else if (!has_primary) return 0;
    if (has_voice != ((p[1] & 0x01u) != 0)) return 0;

    signed_bytes[0] = voice_only ? (outgoing ? 12u : 13u)
                    : oob        ? (outgoing ? 6u  : 7u)
                                 : (outgoing ? 0u  : 1u);
    memcpy(signed_bytes + 1, p, body);
    if (!HMAC(EVP_sha256(), g->ticket + 32, 32, signed_bytes, body + 1, digest, &digest_size))
        return 0;
    if (CRYPTO_memcmp(p + body, outgoing ? zero : digest, 16)) return 0;
    memcpy(p + body, outgoing ? digest : zero, 16);
    return 1;
}

int gateway_packet(const struct packet_gateway *g, uint8_t *p, size_t n, int outgoing)
{
    return gateway_packet_v3(g, p, n, outgoing);
}
