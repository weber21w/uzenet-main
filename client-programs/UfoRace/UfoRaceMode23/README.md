# UFO Race local Video Mode 23

This directory contains the supplied 128x64, 1bpp Arduboy-native vertical-page
renderer. UFO Race draws directly into `sBuffer` and calls `Display()` once after
each completed frame to copy it to the scanout `front_buffer`.

Text support is disabled by the Makefile (`VM23_ENABLE_TEXT=0`) because UFO Race
uses its existing compact 5x7 font. This also avoids requiring `gfx.inc` and
keeps flash use lower.
