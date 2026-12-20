#ifndef UZENET_ENROLL_H
#define UZENET_ENROLL_H

#include "uzebox.h"
#include <avr/pgmspace.h>

/* Optional foreground status callback; never receives credentials. */
extern void (*uzenet_enroll_progress)(PGM_P text);
/* Polled every frame while waiting for the server's reply; nonzero abandons
 * the request (reported as UZENROLL_TIMEOUT). Lets B cancel a held poll. */
extern u8 (*uzenet_enroll_cancel)(void);

#define UZENET_AGREEMENT_VERSION "2026-12-14-v1"
#define UZENET_AGREEMENT_SUFFIX " AGREE:" UZENET_AGREEMENT_VERSION
void UzenetEnrollSetAgreement(u8 accepted);

#define UZENET_ENROLL_PORT 34568u
#define UZENET_ENROLL_ROTATION_PORT 34569u
#define UZENET_ENROLL_STAGE_BANK 1u
#define UZENET_ENROLL_STAGE_BASE 0xE000u
#define UZENET_ENROLL_STAGE_MAX  4608u
#define UZENET_ENROLL_HEADER_BYTES 10u

typedef enum{
	UZENROLL_OK=0,
	UZENROLL_NO_SPIRAM,
	UZENROLL_AT_FAIL,
	UZENROLL_TLS_CONFIG_FAIL,
	UZENROLL_CONNECT_FAIL,
	UZENROLL_SEND_FAIL,
	UZENROLL_TIMEOUT,
	UZENROLL_BAD_REPLY,
	UZENROLL_INVITE_INVALID,
	UZENROLL_INVITE_EXPIRED,
	UZENROLL_INVITE_USED,
	UZENROLL_SERVER_UNAVAILABLE,
	UZENROLL_PAIR_STARTED,
	UZENROLL_PAIR_PENDING,
    UZENROLL_EMAIL_SENT,
    UZENROLL_ACCOUNT_FAILED,
    UZENROLL_ACCOUNT_DATA,
    UZENROLL_ACCOUNT_ID
} UzenetEnrollResult;

typedef struct{
	u8 server_status;
	u8 name_len;
	u8 recovery_len;
	u16 cert_len;
	u16 total_len;
} UzenetEnrollInfo;

typedef struct{
	u8 state;
	u8 match;
	u16 ipd_len;
	u16 ipd_left;
	u16 total;
	u16 expected;
	u8 have_digit;
	u8 done;
	u8 failed;
	u8 header[UZENET_ENROLL_HEADER_BYTES];
	UzenetEnrollInfo info;
} UzenetEnrollParser;

void UzenetEnrollParserInit(UzenetEnrollParser* parser);
void UzenetEnrollParserFeed(UzenetEnrollParser* parser,u8 value);
UzenetEnrollResult UzenetEnrollDownload(const char* host,const char* invite,UzenetEnrollInfo* info);
UzenetEnrollResult UzenetPairRequest(const char* host,const char* token,UzenetEnrollInfo* info);
/* Printable ASCII fields are hex encoded directly to UART, never concatenated. */
UzenetEnrollResult UzenetAccountRequest(const char* host,PGM_P action,const char* first,
    const char* second,const char* third,const char* fourth,UzenetEnrollInfo* info);
u16 UzenetEnrollCertAddress(const UzenetEnrollInfo* info);
void UzenetEnrollReadName(const UzenetEnrollInfo* info,char* out,u8 out_size);
void UzenetEnrollReadRecovery(const UzenetEnrollInfo* info,char* out,u8 out_size);
PGM_P UzenetEnrollResultText_P(UzenetEnrollResult result);

#endif
