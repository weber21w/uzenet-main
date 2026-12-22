# Iteration 137: single-file UZE audio

Corrects build 8's mistaken sidecar packaging. The normal build now appends
the complete version 2 sample image to JOUST78.UZE using the standard packrom
dependency layout: header length at 0x195, FF-padded 60 KiB program slot, and
audio beginning at byte 61,952. The AVR flash length and CRC still describe
only the program.

Startup opens JOUST78.UZE in the SD root and advances through its FAT chain
to the appended image. A full-image CRC16, including the header, validates the
final SPI copy before sound is enabled, covering both SD and SPI transfers.
The root scan ends on the directory end marker or FAT error/end, matching
MegaBomber's lookup. Root lookup and dependency seeking use assembly; the loader
uses sector counters to reduce flash. Shared firmware and bootloader are unchanged.
Pending Joust cancellation changes from another thread are preserved. The client
snapshot in firmware-client pins their dependencies for reproducible builds.

Build: 61,426 program bytes, 49 RAM tiles, 242 bytes stack space. Combined UZE:
191,702 bytes. No sample or gameplay features were removed to make it fit.

The single-file runtime test explicitly forbids a JOUST.SFX sidecar, compares
the appended pack, verifies exact SPI RAM contents, plays both voices and the
three supplemental effects, checks the stack guard and scanline timing, and
starts silent gameplay without BL5. See the build 9 release verification.

Use the filename JOUST78.UZE at the SD root. Old sidecars are ignored. Internal
sound-pack files remain available as build inputs, not user installation files.
