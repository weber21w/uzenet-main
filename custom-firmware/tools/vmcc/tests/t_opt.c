/* Differential test: dense switch jump tables (LD_CODE16 + JMP_REG),
 * offset/negative jump tables with holes, sparse fallback switches, and
 * native SYS_MEMOP memcpy / memset / memcmp via vmcc runtime. */
#include "testlib.h"

static int sw_dense(int x) {
    switch (x) {
        case 0: return 10;
        case 1: return 20;
        case 2: return 30;
        case 3: return 40;
        case 4: return 50;
        case 5: return 60;
        case 6: return 70;
        case 7: return 80;
        default: return -1;
    }
}

static int sw_offset_holes(int x) {
    switch (x) {
        case -3: return 101;
        case -2: return 102;
        case 0:  return 104;
        case 1:  return 105;
        case 3:  return 107;
        default: return 999;
    }
}

static int sw_sparse(int x) {
    switch (x) {
        case 1:    return 11;
        case 100:  return 22;
        case 500:  return 33;
        case 1000: return 44;
        default:   return 0;
    }
}

static unsigned char buf_a[32];
static unsigned char buf_b[32];

int main(void) {
    int i;
    for (i = -1; i <= 9; i++) put(sw_dense(i));
    for (i = -4; i <= 4; i++) put(sw_offset_holes(i));
    put(sw_sparse(1));
    put(sw_sparse(100));
    put(sw_sparse(500));
    put(sw_sparse(1000));
    put(sw_sparse(42));

    memset(buf_a, 0x3C, 32);
    memcpy(buf_b, buf_a, 32);
    put(memcmp(buf_a, buf_b, 32) == 0 ? 1 : 0);
    buf_b[17] = 0x3D;
    put(memcmp(buf_a, buf_b, 32) < 0 ? 1 : 0);
    put(memcmp(buf_b, buf_a, 32) > 0 ? 1 : 0);
    for (i = 0; i < 16; i++) buf_a[i] = (unsigned char)(i + 1);
    memcpy(buf_b, buf_a, 16);
    put(buf_b[0]);
    put(buf_b[15]);
    return 0;
}
