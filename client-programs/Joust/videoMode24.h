/*
 * Uzebox Kernel - Video Mode 24 public interface
 *
 * The real Uzebox video mode owns these symbols.  The desktop port build uses
 * videoMode24_stub.c as a weak compatibility shim so the gameplay/view/backend
 * path can be tested before the AVR renderer is linked.
 */
#pragma once

#if defined(__AVR__)
#include <uzebox.h>
#else
#include "joust7800_types.h"
#endif

/* Public pointer variable used by the renderer. User code owns the buffer. */
extern u8 *vram;

/* Set the first [color][len] pair for the next displayed frame. */
void SetVramPointer(u8 *ptr);

/* Fill the current RLE frame buffer with black [0][255] rows. */
void ClearVram(void);
