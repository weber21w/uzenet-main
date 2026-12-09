#include "uzenet_update.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t sent[13], send_ok = 1, calls;
uint8_t UzenetUpdateSendTunnel(uint8_t tunnel, const uint8_t *data, uint8_t length)
{
    assert(tunnel == 5 && length == sizeof(sent));
    memcpy(sent, data, length); ++calls; return send_ok;
}

int main(void)
{
    const uint8_t id[8] = "MYGAME01";
    UzenetUpdateReply reply = {0};
    assert(UzenetCheckUpdate(id, 0xfedcba98UL));
    assert(!memcmp(sent, "\x01MYGAME01\x98\xba\xdc\xfe", 13));
    assert(UzenetRequestInstall(id, 0x2b2b2b2bUL));
    assert(!memcmp(sent, "\x04MYGAME01++++", 13));
    assert(!UzenetRequestInstall(id, 0) && !UzenetCheckUpdate(NULL, 0) && calls == 2);
    send_ok = 0;
    assert(!UzenetCheckUpdate(id, 1));
    for(unsigned kind = 0; kind < 2; ++kind){
        for(unsigned status = 0; status < 256; ++status){
            uint8_t data[] = {kind ? 'I' : 'C', status, 0x98, 0xba, 0xdc, 0xfe};
            unsigned maximum = kind ? UZENET_INSTALL_ERROR : UZENET_UPDATE_LOCAL_NEWER;
            assert(UzenetUpdateParseReply(data, sizeof(data), &reply) == (status <= maximum));
            if(status <= maximum){
                assert(reply.kind == data[0] && reply.status == status && reply.build == 0xfedcba98UL);
            }
        }
    }
    for(unsigned length = 0; length <= 255; ++length){
        const uint8_t data[] = {'C', 2, 42, 0, 0, 0};
        assert(UzenetUpdateParseReply(data, length, &reply) == (length == 6));
    }
    assert(!UzenetUpdateParseReply(NULL, 6, &reply));
    assert(!UzenetUpdateParseReply((const uint8_t *)"C\2****", 6, NULL));
    assert(!UzenetUpdateParseReply((const uint8_t *)"S\1oops", 6, &reply));
    puts("PASS: asynchronous update/install encoding, exact build, strict reply lengths/status, send failure");
}
