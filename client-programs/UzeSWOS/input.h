#ifndef UZESWOS_INPUT_H
#define UZESWOS_INPUT_H
#ifdef UZESWOS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16;
#else
#include <uzebox.h>
#endif

typedef struct { u16 held, pressed; } SwosInputState;
extern SwosInputState swosInput;
void Input_Init(void);
void Input_Poll(void);
void Input_ConsumePressed(void);
#ifdef UZESWOS_HOST
void Input_HostSet(u16 held);
#endif
#endif
