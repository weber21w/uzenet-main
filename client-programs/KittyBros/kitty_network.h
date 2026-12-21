#ifndef KITTY_NETWORK_H
#define KITTY_NETWORK_H
#include <stdint.h>
#ifndef KITTY_NETWORK
#define KITTY_NETWORK 0
#endif
enum { KN_OFF,KN_BOOT,KN_MATCH,KN_ROOM,KN_WAIT,KN_RUN,KN_ERROR,KN_SYNC,KN_LOBBY,KN_PROFILE };
enum { KS_BEGIN=1,KS_SEND,KS_APPLY,KS_DONE };
enum { KN_LEFT=1,KN_RIGHT=2,KN_JUMP=4,KN_START=8 };
#if KITTY_NETWORK
void kn_begin(uint8_t setup[25],uint8_t local,uint8_t total);
void kn_poll(void);
uint8_t kn_dropin(void);
uint8_t kn_active(void);
uint8_t kn_sync_action(void);
uint16_t kn_sync_offset(void);
uint8_t *kn_sync_data(void);
void kd_sync_begin(uint16_t size);
void kd_sync_next(uint8_t valid);
uint8_t kd_profile_copy(uint8_t out[10]);
void kn_close(void);
uint8_t kn_phase(void);
uint8_t kn_error(void);
uint8_t kn_room_ready(void);
uint8_t kn_seat(void);
/* Local controller port for a canonical seat, or 255 for a remote seat. */
uint8_t kn_local_port(uint8_t seat);
uint8_t kn_local_count(void);
uint8_t kn_player_count(void);
uint8_t kn_hash_due(void);
uint8_t kn_preview_count(void);
uint8_t kn_preview_prefix(void);
uint8_t kn_preview_input(uint8_t index,uint8_t port);
void kn_inputs(uint8_t pads[4]);
void kn_stepped(void);
uint8_t kn_advance(const uint8_t local[2],uint32_t hash);
#else
#define kn_phase() KN_OFF
#define kn_poll() ((void)0)
#define kn_close() ((void)0)
#endif
#endif
