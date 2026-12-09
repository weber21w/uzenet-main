# UNOS remote applications

Build 10 adds a client-native Radio control window using the existing native
UzeNet Radio v5 service, tunnel 1. No guest VM or additional radio decoder
daemon is needed. The UNOS sidecar reserves GUI bandwidth when compact polls
set viewport bit 7, restoring full graphics pacing when it clears. See
[local Radio behavior and memory](../client-programs/UNOS/LOCAL_DESKTOP.md).

Build 8 adds the client's [native desktop and Start menu](../client-programs/UNOS/LOCAL_DESKTOP.md).
The transport can connect without creating a server session. Remote > Lynx uses
HELLO 11 to open the existing native browser directly; HELLO 10 returns to its
workspace. Older client profiles remain supported. Run `python3 test_shell.py`
and `python3 test_stream.py` for the actual C shell/stream integration checks.

The [custom Lynx backend](lynx/README.md) now adds Web to the native workspace.
It exports character/attribute cells as raw UNOS TEXT operations, preserving
the existing build 7 ROM and 128 KiB/4 MiB queue behavior. Enable it with
`--lynx-binary /opt/uzenet/unos-lynx/bin/unos-lynx` alongside `--workspace-root`.

Build 7 adds a server-native [file manager and text editor](../client-programs/UNOS/NATIVE_APPS.md).
Enable it with `--workspace-root /var/lib/uzenet-unos/workspaces`. It uses durable
per-account text files and a compact local TEXT opcode, alongside the existing
emulated desktops. START+SELECT cycles through all three profiles. Native sessions
do not use the emulator desktop quota; the total session cap still applies.
Run `python3 test_native.py` and `python3 test_stream.py` on Linux to validate it.

Build 6 adds a selectable [GEOS 128 headless backend](geos128/README.md) alongside
SymbOS. It uses a custom C128-only VICE frontend, native 80-column capture and a
small virtual GEOS input driver. Hold START+SELECT to switch; the existing
graphics stream and 128 KiB/4 MiB client memory behavior are retained.

## Graphical SymbOS sessions

Build 5 adds credit-controlled line streaming, RAW/RLE/FILL spans and overlapping
COPY rectangles. Graphics advance independently of the cached input RPCs;
two compact input events fit in each poll without changing the browser gateway.
Build 4 tile clients and terminal clients remain supported. See
`../client-programs/UNOS/REMOTE_GUI.md` for the wire format and memory behavior.
Graphics packets remain at most 80 bytes, with 64 or 128 packets in flight.
The server also reuses the existing viewport overlap during panning, using the
same COPY opcode supported by build 5. A per-byte knowledge mask keeps partial
refreshes and rapid reversals correct; the logical origin changes only when the
pan COPY is issued. Newer captures repair the predicted result of issued work.

Build an isolated copy of https://github.com/insane-rabenauge/symbosvm at revision
`991de87e2c0da1fbbd735ce40e7753a0ff31a75e`, then apply the included GPL-2.0-or-later
capture/input hooks and compile with SDL2:

```sh
python3 symbos/prepare.py /path/to/symbosvm
make -C /path/to/symbosvm -j2
```

The hooks capture before the guest pointer is drawn and atomically replace one
latest-frame file at 10 Hz. Input is a private mode-0600 Unix datagram socket.
Each guest input tick consumes at most one transition, preserving queued clicks
and key releases even when the host runs late. Unchanged mouse keepalives are suppressed.
There is no public VM port, guest host-folder mount or client-selected command.
Each session receives a private writable copy of the operator's disk template.
Copying runs in a child, so starting a VM does not block terminal/Room requests.
The template copy can be slow across filesystems; use local server storage.
The private copy is explicitly mode 0600 even if the master is read-only.

Obtain the official guest boot/disk package from
https://symbos.org/download/svm/symbosvm-imgfull.zip and review its guest license
before redistribution. The development download SHA-256 is
`c11ebe044e987413577a137a651818bfde7c9513626440bebd006349bb88c701`.
Guest binaries/images are separate from this source tree. Start the sidecar:

```sh
python3 server.py --room-socket /run/uzenet/room.sock \
  --symbos-binary /opt/symbosvm/bin/Linux-x86_64/symbosvm \
  --symbos-boot /opt/symbosvm/guest/symbosvm.bin \
  --symbos-image /opt/symbosvm/guest/symbosvm.img \
  --symbos-root /run/uzenet-unos --max-desktops 2
```

For systemd, set the same arguments in `UNOS_OPTIONS` in `/etc/uzenet/unos.env`.
The unit creates a private writable runtime directory. The graphical backend is
optional; without these options terminal clients continue working and GUI clients
receive error 5 (backend unavailable). Error 6 means the VM process stopped.
The initial default is two graphical sessions within the total 32-session cap.
The production deployment uses `/var/lib/uzenet-unos` for copies, avoiding the
limited tmpfs space in `/run` for the 251 MiB of allocated disk data per guest.
Disk/VM state survives transport reconnects for the idle retention period, not
service restarts or idle expiry. Durable guest disks remain future work.

Tests (Linux, GCC and the AVR toolchain):

```sh
python3 test_desktop.py
python3 test_stream.py
python3 test_symbos.py --runtime /path/to/guest --binary /path/to/symbosvm --output /tmp/unos-proof
python3 test_symbos.py --stream --runtime /path/to/guest --binary /path/to/symbosvm --output /tmp/unos-stream-proof
```

`test_desktop.py` executes the actual C parser/tile writer against server replies,
checks full viewport convergence, retry idempotence, malformed batches, panning,
and input routing. `test_symbos.py` starts the actual guest, opens Wordpad with
remote pointer input, types text, and compares the streamed viewport to the guest.
The client tools also include `check_avr_desktop.py` for a real native AVR emulator,
TLS Room, sidecar and guest. `../uzenet-browser/unos_fixture.py` and
`test_unos_stream.cjs` exercise the WebAssembly client through an authenticated local
website/bridge. Their credentials are disposable loopback test fixtures.

`server.py` is a Python-standard-library Room sidecar for tunnel **9**. It has no
public listener. Room supplies the account identity and requires `SSH_USE` for
both client requests and delivered terminal output. UNOS output cannot broadcast.
Existing tunnel assignments and game firmware operations are unchanged.

Run as a dedicated service user with access to Room's `/run/uzenet/room.sock`.
The supplied unit uses `nogroup`, matching this repository's Room installer.
Use the actual socket group if the installed server differs.

```sh
python3 server.py --room-socket /run/uzenet/room.sock
```

The default application is a bounded command terminal: HELP, INFO, DATE, CALC,
ECHO. It performs calculations on the server using a limited integer expression
parser. An optional operator-selected PTY application can replace that terminal:

```sh
python3 server.py --command /usr/bin/python3 -q
```

PTY applications run under the service's local account, not under separate Unix
accounts for each Uzenet user. This proof therefore uses the existing privileged
SSH permission and does not enable a general shell by default. Terminal handling
supports ASCII text, cursor positioning, erase, save/restore, basic scrolling and
ignored SGR colors; it is not a full VT100/xterm implementation.

## Installation

After applying the Room source changes and rebuilding/restarting Room, install
the sidecar using `sudo ./install.sh`. This creates a dedicated account and
installs its unit. It does not grant any account permission, deploy firmware,
or change Room provisioning. The service runs the built-in application by default.

## Protocol v1

Client Room frames: `[0xf9][length:u8][payload]`.
Room sidecar envelope: `[user:BE16][tunnel:u8][length:BE16][payload]`.
Every payload begins `[version=1][kind:u8][sequence:LE16][session:LE32]`.

| Kind | Request body | Reply |
| --- | --- | --- |
| 1 HELLO | cols=60, rows=14, RAM banks (2..64), station MAC (6 bytes) | 0x81: header with assigned/resumed session, MAC (6 bytes) |
| 2 POLL | one ASCII/control key, 0 for no key | 0x82: row index + 60 printable bytes; 0x84: zero + 60 history bytes; or 0x83: header only |
| 3 RESYNC | zero | 0x83; all rows become dirty |
| 4 CLOSE | zero | 0x83; fixed PTY application stops |

Error 0xff adds one code: 1 arguments, 2 missing/wrong session, 3 session limit,
4 changed duplicate/out-of-order sequence. The maximum normal reply is 69 bytes.
Only one request may be outstanding. Repeating the exact last request returns
the exact cached reply and does not repeat keys or consume additional history.
Sequence wraps modulo 65536. HELLO permits reconnect/resynchronization; sessions
are scoped by authenticated account, station MAC and server-assigned identifier.
MAC is a routing identifier, not authentication. It is echoed to distinguish
initial replies when Room routes an account's output to multiple consoles.

The server coalesces dirty screen rows and alternates them with queued history.
PTY reads pause before the bounded history queue fills. Defaults: 32 sessions,
five minutes idle retention, 60x14 cells, 256 queued history rows. Sessions are
in memory; server restart loses them and the client starts a new one.

## Tests

```sh
python3 test_server.py
python3 test_link.py --uos-root /path/to/uzenet-master/client-programs/UNOS
python3 test_room.py --uzenet-root ..
```

Room tests compile temporary binaries and use temporary local TLS fixtures,
explicit test identities and loopback sockets. They do not contact the installed
server. Link tests simulate ESP responses; physical hardware, Wi-Fi, provisioning
and sustained UART throughput are separate acceptance work.
