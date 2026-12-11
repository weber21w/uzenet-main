#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../uzenet_boot_handoff.h"

int main(void)
{
    static const uint8_t target[UZ_BOOT_HANDOFF_TARGET_LEN] =
        {'U','Z','R','A','D','I','O',' ','U','Z','E'};
    uint8_t data[UZ_BOOT_HANDOFF_SIZE];
    uz_boot_handoff_build(data, UZ_BOOT_REASON_NO_WIFI, target);
    assert(uz_boot_handoff_valid(data));
    assert(data[10] == UZ_BOOT_REASON_NO_WIFI);
    assert(!memcmp(data + 12u, target, sizeof(target)));
    data[14] ^= 1u;
    assert(!uz_boot_handoff_valid(data));
    puts("PASS: UNTOOL return handoff checksum and packed 8.3 target");
    return 0;
}
