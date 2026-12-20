/*
 * Uzebox Video Mode 20 callbacks.
 * The game supplies its own tile table and does not use the kernel intro logo.
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "uzebox.h"
#include "intro.h"

void DisplayLogo(void)
{
}

void InitializeVideoMode(void)
{
}

void VideoModeVsync(void)
{
	ProcessFading();
}
