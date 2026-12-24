#ifndef ESP_AT_CMD_H
#define ESP_AT_CMD_H

#include "uzebox.h"
#include <avr/pgmspace.h>

typedef struct{
	u8 ok;
    u8 dns_valid,tcp_connected; /* TCP: bit 0 CONNECT, bit 1 queried TCP link zero. */
	u8 error;
	u8 timeout;
	u8 firmware_current;
    u8 legacy_wifi; /* Valid +CWMODE_DEF query response, not merely OK. */
	u8 wifi_has_ip; /* address text goes to esp_wifi_ip/ip6 via EspAtWifiConnected */
    u8 ssl_link; /* CIPSTATUS reports connection zero using SSL. */
    char trans_mode; /* +CIPMODE: digit, 0 until reported. */
	u8 join_error;
	u16 rx_bytes;
	char ntp_time[6]; /* UTC HH:MM, empty until a plausible dated reply. */
    u16 ping_ms;
    u8 ping_valid;
} EspAtResult;

typedef u8 (*EspProbeStatusFn)(u32 baud,u8 attempt,u8 attempts,
	const char* sample,u16 rx_bytes);

/* Last +UNLINK: reply (deferral digit, state digit); not in ENROLL. */
extern char esp_unlink[2];
/* Bootloader 6 privacy/shell state (0=HIDE/BL6, 1=SHOW/UNOS, 2=unknown); not in ENROLL. */
extern u8 esp_bl6_presence,esp_bl6_shell;
u8 EspAtReadBl6Prefs(void);
u8 EspAtSetPresence(u8 show);
u8 EspAtSetBootShell(u8 unos);
u8 EspAtRun(const char* cmd,u16 frames,EspAtResult* r);
u8 EspAtRunRaw(const char* cmd,u16 frames,EspAtResult* r);
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r);
/* Optional foreground-only UI/input hook; never called from HSYNC/ISR. */
void EspAtForegroundIdle(void) __attribute__((weak));
u8 EspAtEnsureCommandMode(void);
u8 EspAtFirmwareCurrent(void);
u8 EspAtReadVersion(void);
extern char esp_at_version[32];
u8 EspAtWifiConnected(void);
/* Read only the target SSID/state; never reads a password. State 255=unknown. */
u8 EspAtWifiSsid(char ssid[33],u8* state);
/* Execute CWJAP using the ESP's existing configuration; no config/PKI writes. */
u8 EspReconnectSavedWifi(void);
u8 EspAtPing(const char* host,u16* milliseconds);
u8 EspAtExitPassthrough(void);
extern u8 esp_time_enabled;
extern char esp_time_utc[6];
extern char esp_wifi_ip[16],esp_wifi_ip6[40],esp_wifi_mac[18];
extern u8 esp_wifi_families,esp_tls_family;
u8 EspAtConnectTls(const char* host,u16 port,u16 frames);
void EspTimeIdle(void); /* Only call while idle; never during another UART operation. */
extern void (*esp_apply_progress)(PGM_P text);
u8 EspApplyDefaults(void);
/* Caller holds an active UiProgressWorkspace lease for the escaped command. */
u8 EspConnectWifi(void);
/* Last connection step and safe numeric diagnostics; never command/password text. */
extern u8 esp_wifi_step,esp_wifi_error,esp_wifi_join_error;
extern u16 esp_wifi_rx;
PGM_P EspWifiStepName(void);
u8 EspProbeAtBaud(u32* found);
u8 EspProbeAtBaudEx(u32* found,EspProbeStatusFn status);
/* Escape passthrough at each supported baud before AT (terminal or boot). */
u8 EspProbeAtBaudEscaped(u32* found,EspProbeStatusFn status);
u8 EspProbeWasCancelled(void);
u8 EspProbeSawData(void);

#endif
