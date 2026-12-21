#ifndef KITTY_ROSTER_H
#define KITTY_ROSTER_H
#include <stdint.h>
#define KR_NAME_WIDTH 10
enum { KR_NAME=1,KR_INPUT,KR_DONE,KR_JOIN };
uint8_t kr_begin(uint8_t secondary[KR_NAME_WIDTH],uint8_t want_second);
void kr_poll(void);
void kr_close(void);
uint8_t kr_transport(void);
uint8_t kr_action(void);
uint8_t *kr_data(void);
uint8_t kr_peer(void);
uint8_t kr_ready(void);
uint8_t kr_known(void);
uint8_t kr_all(void);
void kr_input(uint8_t start);
void kr_next(uint8_t owners_changed);
void kr_end(void);
void kr_handoff(void);
uint8_t kr_glyph(uint8_t ch);
#endif
