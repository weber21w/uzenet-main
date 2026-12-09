#include "uzenet_update.h"

static uint8_t request(uint8_t command, const uint8_t id[8], uint32_t build)
{
    uint8_t packet[UZENET_UPDATE_REQUEST_BYTES];
    if(!id) return 0;
    packet[0] = command;
    for(uint8_t i = 0; i < 8; ++i) packet[i + 1] = id[i];
    for(uint8_t i = 9; i < sizeof(packet); ++i){
        packet[i] = (uint8_t)build;
        build >>= 8;
    }
    return UzenetUpdateSendTunnel(UZENET_UPDATE_TUNNEL, packet, sizeof(packet));
}

uint8_t UzenetCheckUpdate(const uint8_t rom_id[8], uint32_t local_build)
{
    return request(1, rom_id, local_build);
}

uint8_t UzenetRequestInstall(const uint8_t rom_id[8], uint32_t exact_build)
{
    return exact_build ? request(4, rom_id, exact_build) : 0;
}

uint8_t UzenetUpdateParseReply(const uint8_t *payload, uint8_t length,
                              UzenetUpdateReply *reply)
{
    if(!payload || !reply || length != UZENET_UPDATE_REPLY_BYTES) return 0;
    if(payload[0] == UZENET_UPDATE_CHECK_REPLY){
        if(payload[1] > UZENET_UPDATE_LOCAL_NEWER) return 0;
    }else if(payload[0] == UZENET_UPDATE_INSTALL_REPLY){
        if(payload[1] > UZENET_INSTALL_ERROR) return 0;
    }else return 0;
    reply->kind = payload[0];
    reply->status = payload[1];
    reply->build = (uint32_t)payload[2] | ((uint32_t)payload[3] << 8) |
                  ((uint32_t)payload[4] << 16) | ((uint32_t)payload[5] << 24);
    return 1;
}
