/* UNOS SymbOSVM research bridge. GPL-2.0-or-later, like SymbOSVM. */
#ifndef UNOS_CAPTURE_H
#define UNOS_CAPTURE_H
#include <stdint.h>
void unos_capture(uint8_t *pixels, uint32_t *palette);
void unos_poll(void);
int unos_mouse(void);
void unos_close(void);
#endif
