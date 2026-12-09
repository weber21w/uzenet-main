#ifndef UZENET_REMOTE_HELP_H
#define UZENET_REMOTE_HELP_H
/* Read-only support control, before ROM selection, on certificate-authenticated Room.
 * Request: 76 'U' 'H' 1 op len payload[len]. Reply: 'U' 'H' 1 status code[8].
 * BEGIN payload = tool_build LE32, firmware_build LE32. TRACE = one UZDG v2 record.
 * Every request includes 0x76; Room dispatches the initial BEGIN/RESUME and the
 * exclusive help handler consumes later requests. POLL/CLOSE/DETACH have no payload.
 * Never accepts command text, credential data or UART injection. */
#define UH_COMMAND 0x76
#define UH_BEGIN 1
#define UH_TRACE 2
#define UH_POLL 3
#define UH_CLOSE 4
#define UH_RESUME 5 /* v2: existing human code[8], certificate-bound; never creates. */
#define UH_DETACH 6 /* v2: return to tools, keeping original consent/expiry. */
#define UH_WAITING 0
#define UH_CLAIMED 1
#define UH_CLOSED 2
#define UH_EXPIRED 3
#define UH_UNAVAILABLE 4
#define UH_LIMIT 5
#define UH_INVALID 6
#define UH_STALE 7 /* An older connection lease has been replaced. */
#define UH_EVENTS 720
#define UH_SECONDS 600
#define UH_REPLY_BYTES 12
/* v2 reply appends expires_at LE32, remaining seconds LE16 and echoed op u8. */
#define UH_V2_REPLY_BYTES 19
#endif
