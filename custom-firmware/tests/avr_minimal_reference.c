/* Compile the portable reference into the same AVR simulator executable. */
#define um_start ref_start
#define um_abort ref_abort
#define um_flow ref_flow
#define um_request ref_request
#define um_snapshot ref_snapshot
#define um_datagram ref_datagram
#define um_cancel ref_cancel
#define um_set_baud ref_set_baud
#define um_set_baud_cap ref_set_baud_cap
#define um_retry ref_retry
#define um_poll ref_poll
#define um_byte ref_byte
#define um_drive ref_drive
#define um_pin ref_pin
#define um_write ref_write
#include "../client/un_minimal.c"
