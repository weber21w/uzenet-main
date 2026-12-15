#ifndef MG_CONTROLS_H
#define MG_CONTROLS_H
#include <uzebox.h>
/* One report always contains BOTH digital buttons and relative motion. */
typedef struct {u16 buttons;s8 dx,dy;u8 mouse;} MgControlReport;
void MgControls_Init(void);
void MgControls_Poll(void);
MgControlReport MgControls_Take(u8 port);
u16 MgControls_Buttons(u8 port);
void MgControls_Decode(u8 port,u16 buttons,u16 motion);
#endif
