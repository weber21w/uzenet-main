#ifndef MG_NET_H
#define MG_NET_H
#include <uzebox.h>
#define MG_NET_MAX 37
enum { MG_NET_OFF, MG_NET_ENTER, MG_NET_MATCH, MG_NET_PLAY, MG_NET_ERROR, MG_NET_NAMES };
void MgNetBegin(void);
void MgNetPoll(void);
void MgNetClose(void);
u8 MgNetPhase(void);
u8 MgNetSeat(void);
u8 MgNetSend(const u8 *data,u8 length);
u8 MgNetReceive(u8 *data);
u8 MgNetBusy(void);
const char *MgNetName(u8 seat);
void MgNetPreview(const u8 *data,u8 length);
void MgNetDiscardPreview(void);
/* Independent bounded chat queue, below gameplay controls in priority. */
u8 MgNetChat(const char *text,u8 length);
u8 MgNetChatBusy(void);
/* Used by the frame loop to keep UART serviced while waiting for video. */
void MgNetWaitVsync(void);
#endif
