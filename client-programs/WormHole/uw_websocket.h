#ifndef UW_WEBSOCKET_H
#define UW_WEBSOCKET_H

#include <stddef.h>
#include <stdint.h>

#define UW_WS_KEY_BYTES 16u
#define UW_WS_KEY_B64_BYTES 24u
#define UW_WS_OP_CONT 0u
#define UW_WS_OP_TEXT 1u
#define UW_WS_OP_BINARY 2u
#define UW_WS_OP_CLOSE 8u
#define UW_WS_OP_PING 9u
#define UW_WS_OP_PONG 10u

typedef enum { UW_WS_FEED_ERROR=-1,UW_WS_FEED_MORE=0,UW_WS_FEED_EVENT=1 } uw_ws_feed_result;

typedef struct {
    uint64_t frame_len;
    uint64_t frame_pos;
    size_t message_len;
    size_t event_offset; /* Control payload follows any partial data message. */
    uint8_t hdr_state;
    uint8_t fin;
    uint8_t opcode;
    uint8_t message_opcode;
    uint8_t ext_need;
    uint8_t ext_seen;
    uint8_t fragmented;
} uw_ws_parser;

void uw_ws_parser_init(uw_ws_parser *p);
int uw_ws_build_upgrade_request(const char *host,const char *path,const uint8_t key[16],uint8_t *out,size_t cap,size_t *out_len,char key_b64[25]);
int uw_ws_verify_upgrade_response(const uint8_t *header,size_t n,const char key_b64[25]);
int uw_ws_parser_feed(uw_ws_parser *p,const uint8_t *in,size_t in_len,size_t *consumed,
                      uint8_t *payload,size_t payload_cap,size_t *event_len,uint8_t *event_opcode);

#endif
