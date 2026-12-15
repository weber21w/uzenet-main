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
    } else if (p[18] < 1 || p[18] > p[19] || p[19] < 2 || p[19] > 4 ||
               (p[20] != 1 && p[20] != 2 && p[20] != 3 && p[20] != 4 && p[20] != 129 && p[20] != 130) ||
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

int gateway_packet(const struct packet_gateway *g, uint8_t *p, size_t n, int outgoing)
{
    uint8_t signed_bytes[57], digest[EVP_MAX_MD_SIZE], zero[16] = {0};
    unsigned int digest_size;
    unsigned kind, lobby, dropin, wide;
    if (!g->keyed || n < 48 || n > 72 || memcmp(p, "UNR2", 4)) return 0;
    kind = p[4]; dropin = g->ticket[4] == 9;
    lobby = g->ticket[4] >= 8;
    unsigned recovery=gateway_recovery(g);
    unsigned arena_state=!outgoing && kind==0x90 && g->ticket[4]==8 &&
        !memcmp(g->request+2,"JNBBOT01",8) && g->request[10]==76 &&
        !(g->request[11]|g->request[12]|g->request[13]) && g->request[14]=='J' &&
        g->request[15]=='B' && g->request[16]==2 && !g->request[17] &&
        g->request[18]==1 && g->request[19]==4 && g->request[20]==33;
    wide = (kind == 3 || kind == 0x84) && (p[23] & 63) > 2;
    if (!arena_state && !(recovery && kind==(outgoing?15:0x8d)) &&
        (outgoing ? (kind < 1 || kind > (dropin ? 14 : lobby ? 13 : 12) || kind == 8 || (dropin && kind == 13))
                  : (kind < 0x81 || kind > (lobby ? 0x8c : 0x8b)))) return 0;
    if (n != 40U + (wide ? 16U : 8U) * (1U + (p[23] >> 6)) || p[5] != g->ticket[22] ||
        memcmp(p + 6, g->ticket + 10, 8) || (p[23] & 63) != g->ticket[25]) return 0;
    if (arena_state) {
        if(n!=56 || p[23]!=65 || p[22])return 0;
    } else if (kind == 11 || kind == 0x8a) {
        if (n != 72) return 0;
    } else if (kind == 12 || kind == 0x8b) {
        if (n != 48) return 0;
    } else if (n > 48 && !((kind == 3 || kind == 0x84) && (g->ticket[4] == 7 ||
        ((g->ticket[4] == 6 || dropin || g->ticket[4] == 10) && wide && !(p[23] >> 6))))) return 0;
    signed_bytes[0] = outgoing ? ((kind == 11 || kind == 12) ? 6 : 0)
                              : ((kind == 0x8a || kind == 0x8b) ? 7 : 1);
    memcpy(signed_bytes + 1, p, n - 16);
    if (!HMAC(EVP_sha256(), g->ticket + 32, 32, signed_bytes, n - 15, digest, &digest_size))
        return 0;
    if (CRYPTO_memcmp(p + n - 16, outgoing ? zero : digest, 16)) return 0;
    memcpy(p + n - 16, outgoing ? digest : zero, 16);
    return 1;
}
