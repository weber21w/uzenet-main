#ifndef UZENET_RADIO_CONFIG_H
#define UZENET_RADIO_CONFIG_H

/* ESP request 447443 matches the AVR's 447443.1-baud clock divisor closely.
 * Verify AT at the new speed before streaming; retain 115200 fallback. */
#ifndef RADIO_ENABLE_EXPERIMENTAL_BAUD
#define RADIO_ENABLE_EXPERIMENTAL_BAUD 1
#endif

/* Both ports are SNES inputs by default. Uzebus keyboard probes share the
 * latch/clock and can claim port 2, so keyboard polling must be opt-in. */
#ifndef RADIO_ENABLE_UZEBUS_KEYBOARD
#define RADIO_ENABLE_UZEBUS_KEYBOARD 0
#endif

/*
 * Radio-specific settings only.
 *
 * Wi-Fi credentials, preferred UzeNet hostname, TLS client certificate/key,
 * and the persistent 9600-baud ESP UART default are provisioned by UNTOOL
 * and live in the ESP8266. Radio deliberately does not contain them.
 */

/* One direct HTTP/HTTPS station URL, or empty to use the account/server UI. */
#ifndef UZENET_RADIO_DEFAULT_STREAM
#define UZENET_RADIO_DEFAULT_STREAM ""
#endif

/* Used when DEFAULT_STREAM is empty. Radio Browser tag search, up to 8 results. */
#ifndef UZENET_RADIO_DEFAULT_SEARCH
#define UZENET_RADIO_DEFAULT_SEARCH "chiptune"
#endif

/* Resume the server-side last station after login when no fixed stream is set. */
#ifndef UZENET_RADIO_AUTO_RESUME
#define UZENET_RADIO_AUTO_RESUME 1
#endif

/* Eight-byte ROM/service identity used by uzenet-room. This identifies Radio,
 * not the user. User/device identity comes from the ESP client certificate. */
#ifndef UZENET_RADIO_ROM_ID
#define UZENET_RADIO_ROM_ID "UZRADIO1"
#endif

#ifndef UZENET_RADIO_BUILD
#define UZENET_RADIO_BUILD 1UL
#endif

#endif
