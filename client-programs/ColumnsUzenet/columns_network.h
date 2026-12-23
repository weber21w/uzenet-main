#ifndef COLUMNS_NETWORK_H
#define COLUMNS_NETWORK_H
#include <uzebox.h>
enum { CN_OFF, CN_ENTER, CN_MATCH, CN_ROOM, CN_FENCE, CN_PLAY, CN_ERROR, CN_FAIL_STATUS };
void ColumnsNetworkBegin(void);
void ColumnsNetworkPoll(void);
void ColumnsNetworkLoaded(void);
void ColumnsNetworkClose(void);
u8 ColumnsNetworkPhase(void);
u8 ColumnsNetworkError(void);
const char *ColumnsNetworkStatusText(void);
u8 ColumnsNetworkStatusRev(void);
u8 ColumnsNetworkSeat(void);
u32 ColumnsNetworkSeed(void);
u8 ColumnsNetworkFetchName(u8 seat, char *out, u8 max_len);
u8 ColumnsNetworkLocal(u16 record, u16 *accepted);
u8 ColumnsNetworkRemote(u16 *record);
void ColumnsNetworkOffer(u8 source,u8 garbage,u8 curse);
void ColumnsWaitVsync(u8 frames);
#endif
