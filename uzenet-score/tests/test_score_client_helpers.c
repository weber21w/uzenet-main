#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../../uzenet-room/uzenet_compact_protocol.h"

int main(void){
    uint8_t a[5], b[6];
    assert(UzenetScoreBuildSubmit(a, 0x12345678UL) == 5);
    assert(a[0] == UN_SCORE_CMD_SUBMIT && a[1] == 0x12 && a[2] == 0x34 && a[3] == 0x56 && a[4] == 0x78);
    assert(UzenetScoreBuildSubmitBoard(b, 7, 0x89abcdefUL) == 6);
    assert(b[0] == UN_SCORE_CMD_SUBMIT_BOARD && b[1] == 7 && b[2] == 0x89 && b[3] == 0xab && b[4] == 0xcd && b[5] == 0xef);
    puts("PASS: tiny client high-score payload builders");
    return 0;
}
