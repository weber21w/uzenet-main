#ifndef UZENET_WORMHOLE_TRANSPORT_H
#define UZENET_WORMHOLE_TRANSPORT_H
#include <stddef.h>
#include <stdint.h>
#include "uzenet_boot_client.h"
#include "uw_websocket.h"
#define UZE_WORM_ESP_SNI_MAX 63u
#define UZE_WORMHOLE_WS_RUN_BAUD 115200UL
typedef int (*UzeWormholeRandomFn)(void *ctx,uint8_t *out,size_t n);
typedef enum {UZE_WORM_ESP_OK=0,UZE_WORM_ESP_BAD_ARG,UZE_WORM_ESP_NO_AT,UZE_WORM_ESP_SNI_QUERY_FAILED,UZE_WORM_ESP_COMMAND_FAILED,UZE_WORM_ESP_CONNECT_FAILED,UZE_WORM_ESP_PASSTHROUGH_FAILED,UZE_WORM_WS_HTTP_FAILED,UZE_WORM_WS_PROTOCOL_FAILED,UZE_WORM_WS_CLOSED,UZE_WORM_WS_TIMEOUT} UzeWormholeTransportResult;
typedef struct {char saved_sni[UZE_WORM_ESP_SNI_MAX+1u];uint8_t have_saved_sni,raw_mode,fast_baud;uint8_t passive_mode,io_failed,rx_pos,rx_len;uint8_t rx[32];} UzeWormholeEspTransport;
typedef struct {UzeWormholeEspTransport esp;uw_ws_parser parser;UzeWormholeRandomFn random;void *random_ctx;} UzeWormholeWebSocket;
/* Bounded normal-mode socket I/O. ESP buffers TCP/SSL data while AVR crypto
 * or SD writes run; no extra hardware flow-control wire is needed. */
int UzeWormholeEspStreamBegin(UzeWormholeEspTransport*,size_t);
int UzeWormholeEspStreamEnd(UzeWormholeEspTransport*);
int16_t UzeWormholeEspStreamGet(UzeWormholeEspTransport*);
UzeWormholeTransportResult UzeWormholeEspOpenTls(UzeWormholeEspTransport*,const char*,uint16_t,uint16_t,uint16_t);
UzeWormholeTransportResult UzeWormholeEspOpenTcp(UzeWormholeEspTransport*,const char*,uint16_t,uint16_t,uint16_t);
UzeWormholeTransportResult UzeWormholeEspRestoreSavedLink(UzeWormholeEspTransport*,uint16_t);
UzeWormholeTransportResult UzeWormholeWebSocketOpen(UzeWormholeWebSocket*,const char*,uint16_t,const char*,UzeWormholeRandomFn,void*,uint8_t*,size_t,uint16_t,uint16_t,uint16_t);
UzeWormholeTransportResult UzeWormholeWebSocketSendText(UzeWormholeWebSocket*,const uint8_t*,size_t);
UzeWormholeTransportResult UzeWormholeWebSocketReceiveText(UzeWormholeWebSocket*,uint8_t*,size_t,size_t*,uint16_t);
UzeWormholeTransportResult UzeWormholeWebSocketClose(UzeWormholeWebSocket*,uint16_t);
const char *UzeWormholeTransportResultText_P(UzeWormholeTransportResult);
#endif
