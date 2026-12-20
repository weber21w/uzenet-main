# Native UNOS workspace (development build 7)

The third desktop runs UNOS application logic directly in the server sidecar.
It provides a file manager and ASCII text editor at 248x160, with 31x20 text
cells, true lowercase, a visible insertion cursor and an onscreen keyboard.
No emulator is required for these applications. SymbOS and GEOS remain available.

The Web button now opens [custom Lynx](../../uzenet-unos/lynx/README.md), a
server-side HTML browser that exports raw TEXT commands. It uses this same
build 7 ROM. Prev/Next/Open navigate links and forms; URL (or START) opens
address entry, SELECT returns to the workspace, and the top-right X closes it.
The editor buffer is retained while browsing. Direct pointer selection of page
links, inline images, video and JavaScript are not implemented.

START+SELECT cycles SymbOS -> GEOS 128 -> UNOS workspace -> SymbOS. Browser:
hold Enter+Tab. D-pad moves the pointer and A clicks (browser arrows and S).
In the native workspace START saves and SELECT toggles the file list/editor (browser
Enter and Tab). X sends the character chosen with L/R; Y sends Enter (browser
W, Shift keys and Q). Choosing Keys shows a clickable ASCII keyboard, including
lowercase and punctuation, without requiring a physical keyboard.

Choose New, enter a filename and send Enter. An empty filename generates
note001.txt, note002.txt, etc. Save writes the file to the authenticated account's
server workspace. Select a file and choose Open to edit it. The toolbar provides
cursor movement, Home/End, Backspace and Delete. Long lines and documents scroll
to keep the insertion point visible. Files returns to the list without dropping
the edit buffer. New/Open refuse to replace unsaved changes; Discard explicitly
clears that buffer. Saves detect changes from another device instead of silently
overwriting them.

Each account can keep 64 files, with a total 1 MiB quota and 32 KiB per file.
Names use ASCII letters, digits, dots, underscores and hyphens, up to 31
characters. This first version has a flat directory and accepts ASCII text;
binary and non-ASCII files are rejected. Saved files survive disconnects,
session expiry and service restarts. Unsaved buffers live only in the session
and expire under the existing idle-retention policy. Compiler, program launch,
subdirectories, rename and delete tools are not implemented in this build.

Enable the server application with:

```
python3 server.py ... --workspace-root /var/lib/uzenet-unos/workspaces
```

Workspaces use the Room-supplied account identity. Client filenames cannot
select host paths. Reads reject symbolic links and special files. Writes use
mode-0600 temporary files, fsync, a revision check under an account-directory
lock, and atomic replacement. The native workspace does not consume one of the
two emulator desktop slots; the total session limit still applies.

## Compact local text drawing

HELLO kind 10 selects the native profile; it otherwise uses the same 17-byte
HELLO, 20-byte input poll, session identity, 80-byte maximum graphics packet,
credit window and applied acknowledgements as the existing line stream.
Input key 19 means Save only for this profile. Native viewports remain (0,0).

The new graphics operation is:

```
4, cell_row, cell_column, colors, count, ASCII[count]
```

Rows are 0..19, columns 0..30, count 1..31, and each character is 32..126.
Colors bits 0..1 select foreground and bits 2..3 background. Each character
replaces its complete opaque 8x8 cell using the shared column-major 5x7 font,
with one blank pixel at the left and two at the right. The last scanline is
blank. Old clients receive no TEXT commands unless they request profile 10.

The receiver validates the whole packet before SPI staging. It renders text
one scanline at a time within the existing bounded foreground work loop,
preserves UART service, and acknowledges only after all eight rows are applied.
The sender predicts issued commands and coalesces unsent intermediate screens.
Retries cannot type twice or reapply a graphics operation.

The 128 KiB configuration retains 64 external queue slots; 4 MiB uses 128.
The two RX slots per scanline, UART baud, display timing and weighted-sampling
hint are unchanged. Static AVR RAM remains 2857 bytes; flash is approximately
22 KiB. Physical hardware has not yet been validated.

Validation:

```
make -C default check check-remote UNOS.UZE
cd ../../uzenet-unos
python3 test_native.py
python3 test_stream.py
```

The native tests check disk persistence, account isolation, revision conflicts,
path/link/device rejection, quotas, editing, stream replay and reconnect repair.
The actual C renderer is checked at both RAM sizes for all printable characters,
all 16 foreground/background combinations, malformed commands and interrupted
rendering. The browser fixture test is `uzenet-browser/test_native_web.cjs`.
