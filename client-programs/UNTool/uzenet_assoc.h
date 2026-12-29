#ifndef UZENET_ASSOC_H
#define UZENET_ASSOC_H

#include "uzebox.h"
#include "esp_coproc_ctl.h"
#include <avr/pgmspace.h>

typedef enum{
	UZASSOC_OK=0,
	UZASSOC_AT_FAIL,
	UZASSOC_SSL_CONFIG_FAIL,
	UZASSOC_SAVE_LINK_FAIL,
	UZASSOC_REBOOT_FAIL,
	UZASSOC_LINK_PING_FAIL,
	UZASSOC_CERT_LOGIN_FAIL
} UzenetAssocResult;

/* Save the ESP-AT v2.3 mutual-TLS passthrough link, reboot, then prove both the
 * raw link (0x37 -> 0x38) and the normal certificate-only Room probe. On
 * success the ESP remains in passthrough ready for a game/Radio handoff. */
UzenetAssocResult UzenetConfigureAndVerifySavedLink(const char* host);
/* Probe the existing saved tunnel from AT mode, then restore AT mode.
 * 1: server replied, 0: not ready/no reply, 2: could not restore AT mode. */
u8 UzenetCheckSavedLink(void);
/* Call after EspHwResetNormal and reopening 9600 baud, without AT commands.
 * Prove automatic raw reconnect, then verify SSL through CIPSTATUS.
 * 1: active, left in raw passthrough for ROM handoff; 0: not ready, left in
 * AT mode; 2: AT restore failed. No ROM identity is selected. */
enum {UZSSL_WAIT,UZSSL_ESCAPE,UZSSL_STATUS,UZSSL_RESUME,UZSSL_REPLY,UZSSL_ACTIVE};
enum {UZSSL_OK,UZSSL_NO_AUTO_REPLY,UZSSL_AT_UNAVAILABLE,UZSSL_STATUS_FAILED,UZSSL_NO_SOCKET,UZSSL_SEND_FAILED,UZSSL_NO_PROMPT,UZSSL_NO_REPLY,UZSSL_TX_FAILED};
extern u8 uzenet_ssl_failure;
extern void (*uzenet_ssl_progress)(u8 stage,u8 attempt);
u8 UzenetCheckSslAutoconnect(void);
u8 UzenetResumeBootSsl(void);
/* One bounded raw link challenge. Never sends AT, changes settings or selects a ROM. */
u8 UzenetPollSavedLink(void);
/* Query latest published UNTool build over the active saved tunnel (0x3A).
 * Returns 0 if unavailable or not in tunnel mode; never closes the tunnel. */
u32 UzenetCheckToolBuild(void);
PGM_P UzenetSslFailureText(void);
PGM_P UzenetSslFailureTextFor(u8 failure);
PGM_P UzenetAssocResultText_P(UzenetAssocResult result);
/* Crisp 1-line diagnosis populated when UzenetConfigureAndVerifySavedLink fails
 * (crash/TLS error/Wi-Fi IP/SNTP time), or NULL if none. */
PGM_P UzenetAssocDiagText_P(void);
/* Returns 1 and copies the last COPROC_SYS_LINK_TEST result when available. */
u8 UzenetAssocLastLinkTest(EspCoprocLinkTestRes* out);

#endif
