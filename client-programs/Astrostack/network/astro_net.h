#ifndef ASTRO_NET_H
#define ASTRO_NET_H

#include <stdbool.h>
#include <stdint.h>

enum {
    ASTRO_NET_OFF = 0,
    ASTRO_NET_CONNECTING,
    ASTRO_NET_MATCHED,
    ASTRO_NET_BARRIER,
    ASTRO_NET_READY,
    ASTRO_NET_ERROR
};

enum {
    ASTRO_NET_ERR_NONE     = 0,
    ASTRO_NET_ERR_MODULE   = 21,
    ASTRO_NET_ERR_TIMEOUT  = 22,
    ASTRO_NET_ERR_BAUD     = 23,
    ASTRO_NET_ERR_PROTOCOL = 24
};

#define ASTRO_NET_GAME_ID "ASTROSTK"

void AstroNet_Init(void);
void AstroNet_Start(void);
void AstroNet_Stop(void);
void AstroNet_Poll(void);

void AstroNet_PauseFlow(void);
void AstroNet_ResumeFlow(void);
bool AstroNet_EnterBarrier(uint8_t label);

bool AstroNet_Exchange(uint8_t local_pad, uint8_t *p0_pad, uint8_t *p1_pad);
void AstroNet_CompleteStep(uint32_t state_hash);

uint8_t AstroNet_Status(void);
uint8_t AstroNet_LocalSeat(void);
uint8_t AstroNet_Error(void);
uint32_t AstroNet_Seed(void);
const char *AstroNet_StatusText(void);
const char *AstroNet_PlayerName(uint8_t seat);

#endif
