#ifndef UNTOOL_DIAGNOSTICS_H
#define UNTOOL_DIAGNOSTICS_H
#include "uzebox.h"
#include <avr/pgmspace.h>
#define DIAG_BASE 0xD400u
#define DIAG_CAPACITY 360u
#define DIAG_FILE_BYTES 32768UL
#define ESP_DIAG_OFFSET (61952UL+512UL+3145728UL+262144UL)
enum {DIAG_START=1,DIAG_AT,DIAG_SSL,DIAG_RESULT};
/* Pairing breadcrumbs: one byte per step in SPI RAM bank 1, after the ring
 * (ends 0xDF50) and before the enrollment stage (0xE000). They survive a
 * reset and a fresh UNTool start. FF = not reached; else the step's result
 * code (0 = OK) or, for slot 2, the poll attempt number (low byte).
 * 0 0xA5 armed, 1 start reply, 2 last poll attempt, 3 last poll result,
 * 4 enrollment result, 5 credential check, 6 install begun, 7 unused,
 * 8 install result, 9 saved-link result, 10 setup complete. */
#define CERT_DIAG_BASE 0xDFC0u
#define CERT_DIAG_MAGIC 0xC7u
/* Compact cert-enrollment diagnostic snapshot in SPI RAM bank 1 (0xDFC0..0xDFD3).
 * Persists across resets/overlays without storing any secrets, keys, or UART text. */
typedef struct {
    u8  magic;        /* CERT_DIAG_MAGIC when valid */
    u8  phase;        /* 1=CA, 2=enroll/pair, 3=cert_install, 4=link_verify, 5=esp_enroll */
    u8  code;         /* phase-specific result code */
    u8  ssl_stage;    /* EspCoprocSslInfo.stage */
    s8  ssl_result;   /* EspCoprocSslInfo.result */
    u8  wifi_flags;   /* bit0=conn bit1=ntp bit2=has_ssl bit3=has_wifi bit4..6=pki(ca,cert,key) */
    s8  rssi;         /* Wi-Fi RSSI dBm */
    u8  sysflash_err; /* esp_sysflash_last_err */
    s16 esp_err;      /* EspCoprocSslInfo.last_esp_err */
    s16 tls_err;      /* mbedTLS error (SSL_INFO or LINK_TEST) */
    s16 cert_flags;   /* mbedTLS cert verify flags */
    s16 sys_err;      /* lwIP/socket errno */
    u16 heap_kb;      /* free/min heap in KiB */
    u8  lt_stage;     /* EspCoprocLinkTestRes.stage (0xFF if none) */
    u8  chk;          /* XOR checksum of preceding bytes */
} CertDiagSnap;

#define PAIR_CRUMB_BASE 0xDFE0u
#define PAIR_CRUMBS 11u
void DiagInit(u8 fresh);
void DiagRecord(u8 kind,u8 id,u8 result,u16 value);
u8 DiagRead(u16 index,u8* record);
u16 DiagCount(void);
u8 DiagCommand(const char* command,u8 flash);
void CertDiagSave(const CertDiagSnap* snap);
u8 CertDiagLoad(CertDiagSnap* snap);
u8 DiagExport(void);
void DiagExportRun(void);
void DiagFormatLine(u16 index,char line[64]);
void DiagRun(void);
#endif
