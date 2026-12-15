#ifndef JNB_LINK_H
#define JNB_LINK_H

#include <uzebox.h>

#ifndef JNB_LINK_CABLE
#define JNB_LINK_CABLE 0
#endif
#ifndef JNB_LINK_ROLE
#define JNB_LINK_ROLE 0
#endif

#if JNB_LINK_ROLE < 0 || JNB_LINK_ROLE > 1
#error JNB_LINK_ROLE must be 0 (P1) or 1 (P2)
#endif

/* One-byte wire format: 10tttiii
 *   tt t = simulation tick modulo 8
 *   iii  = LEFT, RIGHT, JUMP
 * 0x80..0xbf are therefore the only legal gameplay bytes. */
#define JNB_LINK_WIRE_MARKER 0x80u
#define JNB_LINK_WIRE_MASK   0xc0u
#define JNB_LINK_HISTORY     8u
#define JNB_LINK_MAX_LEAD    4u
#define JNB_LINK_STABLE_TICKS 8u

#define JNB_LINK_IN_LEFT  0x01u
#define JNB_LINK_IN_RIGHT 0x02u
#define JNB_LINK_IN_JUMP  0x04u

void JnbLink_Init(void);
u8 JnbLink_Field(u8 rawPad, u8 *p0Pad, u8 *p1Pad);
u8 JnbLink_LagFields(void);

#ifdef JNB_HOST_TEST
void JnbLink_HostInject(u8 value);
void JnbLink_HostResetTx(void);
void JnbLink_HostSetTxBlocked(u8 blocked);
u16 JnbLink_HostTxCount(void);
u8 JnbLink_HostTxAt(u16 index);
u16 JnbLink_HostSimFrame(void);
u16 JnbLink_HostCaptureFrame(void);
#endif

#endif
