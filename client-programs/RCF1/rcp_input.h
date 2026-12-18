#pragma once
/* UzeVBP-compatible raw controller/mouse polling. Extended mouse words use
 * the kernel's existing joypad1_status_hi / joypad2_status_hi storage.
 * This experiment captures mouse data; game input mapping is unchanged. */
void RcpReadControllers(void);
