#ifndef UZENET_ASSOC_H
#define UZENET_ASSOC_H

#include "uzebox.h"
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
PGM_P UzenetAssocResultText_P(UzenetAssocResult result);

#endif
