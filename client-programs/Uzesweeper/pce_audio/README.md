Adapted from the user's local ../SokobanWorld/pce_audio implementation.
The supplied PCE bank and VM images are preserved byte-for-byte. The game uses
tracks America, Egypt, China, South Pole and Japan, plus the supplied clear/SFX
entries. The VM source is retained alongside its prebuilt images.

Uzesweeper changes the online mixer to its existing 64-byte RX / 16-byte TX
UART rings at 115200 baud, retaining the exact 224-cycle HSYNC timing. Each RX
releases PA7 to pause the ESP; foreground flow control resumes only with an
empty RX ring. Sprite RAM is never used for persistent UART/audio state.

uzesweeper_audio.inc finds the PCE5 bank appended directly after the padded
60 KiB program and 512-byte UZE header. The entire deployable cartridge is one
file, packaged through packrom dependency=. No SOKOWRLD.DAT or other sidecar is
opened or required.
