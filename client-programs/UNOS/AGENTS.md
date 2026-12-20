# UNOS client workspace

This is the active UNOS client source at
`C:/uzenet-master/client-programs/UNOS`. Continue client development here.
The former `C:/uzebox-master/demos/UNOS` directory has been moved.

For the Linux migration and latest conversation checkpoint, read
`DEVELOPMENT_HANDOFF.txt`. The local CUzeBox UART fix and portable evidence
are also preserved in `reference/cuzebox-uart-txc-handoff/`.

The included `kernel/` is UNOS-specific. Build from `default/`; the sibling
Uzebox SDK supplies packrom. See README.md and VIDEO_2BPP.md for profiles,
memory layout and validation. The server sidecar is `../../uzenet-unos/`.

Default remote mode is 248x160 2bpp with two UART RX slots. Preserve the
128 KiB minimum, optional 4 MiB support and the weighted-sampling UZE hint.
Run `make check check-remote` and build `UNOS.UZE` after relevant changes.

Build 10 boots the local shell (`remote/shell.c`) while connecting in the
background; no server session starts until an app is chosen. Keep the menu
registry in `remote/apps.inc`, native SPI backing framebuffer at 0x4000,
and offline operation. Run server `test_shell.py` and `test_stream.py` after
shell/link/stream changes. Browser integration is `test_shell_web.cjs`.

Lynx uses a client-native movable/resizable window and WINDOW_POLL 12. Keep
its remote interior in the backing plane; local borders/outlines/menu must
never overwrite that plane. Geometry commits retain stream serials and force
full server cell repair. Preserve legacy full-screen STREAM_POLL 8 clients.

Radio is a local app controlling the existing native Radio v5 server over
tunnel 1 alongside GUI tunnel 9. Preserve shared-frame TX boundaries, audio
credit, no idle/silent network audio, the 16 KiB/1 MiB external PCM rings,
and background playback. Pause/Stop/disconnect flush PCM and center locally.
GUI poll viewport bit 7 reserves bandwidth while audio plays. Run
uzenet-unos/test_radio.py and browser test_shell_web.cjs with --radio-test.
