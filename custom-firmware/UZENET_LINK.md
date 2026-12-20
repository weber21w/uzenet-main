# UzeNet-only saved link (design, 2026-12-20, not implemented)

Replaces the deferral switch in DEFERRED_LINK.md. Status: for review. Nothing
here is built yet; the bench questions at the end need answers first.

## Goal

Programs written for stock ESP-AT expect the module to power on with Wi-Fi
joined, the stock baud rate, and **no** tunnel: they send AT commands at once
and never send `+++`. Today UN_TOOL saves the UzeNet link with
`AT+SAVETRANSLINK`, so it starts at power-on and those programs talk into a
TLS tunnel instead.

The UzeNet link becomes a separate, UzeNet-only saved link:

- The stock saved link (`AT+SAVETRANSLINK`, `CIPMODE`) is the user's again.
  A plain AT program may save one, and it starts at power-on exactly as on
  stock firmware. Plain AT programs never see the UzeNet link.
- The UzeNet link lives in its own record and never starts at power-on. It
  starts only on a UzeNet trigger: the PA7 start pulse, a UN session entry
  pulse, or `AT+UNLINK`.
- A trigger while a stock connection runs closes it for this session (its
  saved record is kept), then starts the UzeNet link. There is still only one
  TLS link at a time: the ESP8266 has heap for one.
- There is no deferral setting any more: the UzeNet link always waits.

Wi-Fi (`CWJAP`) and the default UART speed (`UART_DEF`, 9600 from UN_TOOL)
are separate settings and do not change.

## What exists today (main 948ae8b)

- `firmware/un_saved_link.inc` (CONFIG_UN_DEFERRED_LINK) already does the
  hard part:
  - It wraps the AT core's boot call `at_trans_client_init(record)`.
  - It captures the socket task's "reconnect" timer.
  - It can start a link later, as boot would: `__real_at_trans_client_init`
    with a 4-byte-aligned 144-byte record, then start the timer, on its own
    3584-byte task.
  - Only the record's source changes: ours instead of
    `at_nvm_trans_config_get`.
- The start triggers exist and are tested:
  - the PA7 start pulse (150-400 ms low after 100 ms high, `unlp_sample`);
  - session entry while the link is held (`unsl_entry`);
  - `AT+UNLINK`.
- UzeNet settings already use their own NVS namespace, `uzenet`. It holds
  `linkdefer` and the player names `player0..`; the AT core does not read it.
- The client certificate is not in NVS. UN_TOOL writes it with
  `AT+SYSFLASH` into the raw partitions `client_ca`, `client_cert` and
  `client_key` (UNTool/esp_sysflash.c).

UN_TOOL's link save today (`config_saved_link`, UNTool/uzenet_assoc.c) runs
with `AT+SYSSTORE=1`, so each setting is persisted into the stock state:

    AT+CIPCLOSE, AT+SYSSTORE=1, AT+CIPMUX=0, AT+CIPMODE=1,
    AT+CIPSSLCCONF=3,0,1, AT+CIPRECONNINTV=10, AT+CIPSNTPCFG=1,0,
    AT+CIPSSLCCN="<host>", AT+CIPSSLCSNI="<host>", AT+UART_DEF=9600,8,1,0,0,
    [AT+CIPV6=1], AT+SAVETRANSLINK=1,"<host>",34567,"SSL"|"SSLv6"

The persisted `CIPMODE=1` and `CIPSSLCCONF` are part of the problem: a plain
AT program inherits them even when no link is saved.

## Record

NVS namespace `uzenet`, key `link`, one blob. The start applies everything in
it, so a plain AT program that changes `CIPSSLCCONF`, `CIPMUX` or SNI cannot
break the UzeNet link.

    u8   version         1
    u8   kind            1 SSL over IPv4, 2 SSL over IPv6 (SSLv6)
    u16  port            34567
    u16  keepalive       seconds, as SAVETRANSLINK's keep_alive
    u16  reconnect       CIPRECONNINTV units (100 ms)
    u8   auth            CIPSSLCCONF type (3: mutual)
    u8   pki, ca         certificate and CA indexes (0, 1)
    char host[64]        as SAVETRANSLINK (64 bytes in the stock record)
    char sni[64]         empty: host
    char cn[64]          empty: host

## Commands (UzeNet firmware only; stock firmware answers ERROR)

    AT+UNLINKSAVE="<host>",<port>,"SSL"|"SSLv6"[,<keepalive>]
        Save the record. The SSL fields are taken from the current
        CIPSSLCCONF / CIPSSLCCN / CIPSSLCSNI / CIPRECONNINTV, so UN_TOOL sets
        those first with AT+SYSSTORE=0 (RAM only) and the stock persisted
        state stays untouched.
    AT+UNLINKSAVE?   +UNLINKSAVE:"<host>",<port>,"<kind>",<keepalive>
    AT+UNLINKDEL     delete the record
    AT+UNLINK?       +UNLINK:<saved 0|1>,<state>
    AT+UNLINK        start it now: OK, then "\r\n>" and passthrough (unchanged)
    AT+UNLINK=<n>    ERROR (the deferral setting is gone)

`+UNLINK:` keeps its shape; its first field changes from "deferral on" to
"UzeNet link saved". UN_TOOL 2026121901 shows field 1 = 1 as "link waits for
a game to start it", which is now true. Its (X) toggle gets ERROR and shows
"Power-on setting not saved"; it should self-update before this firmware
installs.

States (`un_saved_link.h`): NONE 0 (no record), HELD 1 (saved, waiting),
STARTED 2, FAILED 3, STARTING 5. BOOT 4 goes away: the UzeNet link never
starts at boot.

## Boot

- `__wrap_at_trans_client_init` always calls the real function: a stock
  saved link starts as on stock firmware.
- A valid `uzenet/link` record sets the state to HELD; nothing connects.
- With both saved, the stock link starts at boot, and a UzeNet trigger
  replaces it for that session.

## Start (one trigger)

On the existing `un-link` task, after `un_link_claim`:

1. If a stock connection is open, stop it:
   - leave passthrough if the AT task is in it;
   - close every link and any `CIPSERVER`;
   - stop the reconnect timer.

   The stock saved record is not touched. The program that sent the trigger
   owns the ESP for this session; after the next reset the stock behaviour
   returns.
2. Apply the record in RAM only: CIPMUX 0, the SSL type and indexes for link
   0, CN, SNI, the reconnect interval, and IPv6 for SSLv6.
3. Build a stock-format 144-byte record (enabled 1, type, host, port,
   keepalive; offsets as DEFERRED_LINK.md lists them). Then run today's
   `un_link_go`: `__real_at_trans_client_init`, then start the reconnect
   timer. After drops the AT core reconnects from its RAM copy (`s_plink`),
   so it stays on the UzeNet link.

## Migration (once, on the first boot of this firmware)

Everyone set up so far has the UzeNet link in the stock record, which starts
at power-on. On first boot, the firmware checks whether all of these hold:
- `uzenet/linkmig` is unset;
- there is no `uzenet/link`;
- the stock record is enabled, type SSL or SSLv6, port 34567.

If they do:
1. Copy host, port, kind and keepalive, plus the current SSL type, indexes,
   CN, SNI and reconnect interval, into `uzenet/link`.
2. Clear the stock record (as `AT+SAVETRANSLINK=0`) and persist `CIPMODE=0`.
3. Erase `uzenet/linkdefer`.

In every case it then sets `uzenet/linkmig=1`. Doing this in the firmware
covers every update path (UN_TOOL, OTA, a flasher).

**Gate: migration breaks every published program that expects the tunnel at
power-on and sends no start pulse.** Before this firmware ships, each one is
rebuilt with the current `uzenet_boot_client` (it pulses since 7f8512c) and
republished.

A source scan of `client-programs/` (2026-12-20; check each published build,
not just its source):

| How it reaches UzeNet | Programs | With this design |
|---|---|---|
| UN session (`un_minimal`) | Barbarian, Megatris, Amoebax, Columns, BlockAttack, JumpnBump, RCF1, WolfenduinoEX, FrogFeast, BoneShakers, MarbleMadness, Uzesweeper and the other session games | Works: session entry starts the held link (no change needed) |
| Boot tunnel, sends the pulse | UzenetRadio (build 51 published), Backgammon, WormHole | Works once the published build has the pulse: check Backgammon (published build 1) |
| Boot tunnel, no pulse in source | the fujinet-* games (Fujirkle, Fujitzee, 5 Card Stud, Holdem, Battleships, Connect Four, Reversi, Checkers, Chinese Checkers, ...), Lichess, QuadraPong | Breaks until rebuilt: most build from `uzenet-uzebox-client`, which already pulses, so a rebuild may be enough; fujinet-battleship, fujinet-fujitzee and QuadraPong keep their own copy |
| Boot tunnel, pulse removed | Contra: 7f8512c added the pulse; 1447f03 (uzenet-main #33, 2026-12-20) took it out again when it synced the source to published build 5 | Breaks until a build with the pulse ships |
| Raw AT, no boot client | UNOS, MegaDoom (DoomNew), RomUpdater, Uzenet Browser, UNTool | Check each: anything that relies on the boot tunnel breaks |

## UN_TOOL

- Setup and Repair save with `AT+SYSSTORE=0`, then the SSL settings, then
  `AT+UNLINKSAVE`. No `SAVETRANSLINK`, no persisted `CIPMODE=1`.
  `UART_DEF=9600` stays persisted, as today.
- Its startup check and certificate verification start the link with
  `AT+UNLINK` (already done when no SSL socket is found) and read
  `AT+UNLINK?`.
- Repair: remove the power-on toggle. It shows "UzeNet link saved; it starts
  when a UzeNet game asks". If a stock saved link exists (`AT+CIPMODE?`,
  `AT+SAVETRANSLINK?` if the core answers it), say that it belongs to other
  software.
- The update check (tool_update_check.c) opens its own SSL connection
  (`CIPSSLCCONF=2,0,0`) and is unaffected. Its RAM-only settings must not
  persist, so it needs `SYSSTORE=0` too.

## Emulator (cuzebox-ex)

- New settings for the private record, for example `EspAtUzenetLinkHost`,
  `...Port`, `...Kind`, `...KeepAlive`. The existing `EspAtTranslink*` keys
  keep their meaning: the stock saved link, which starts at boot. Many game
  test configs in uzenet-main set them and expect that.
- `AT+UNLINKSAVE`, `AT+UNLINKSAVE?`, `AT+UNLINKDEL`, and the new
  `AT+UNLINK?` field. A trigger closes a running stock link and starts the
  private one.
- `EspAtTranslinkDefer` goes away. No migration in the emulator: configs are
  explicit.
- `tools/uzenet_local.py` and `tools/test_uzenet_room.py` (and the Radio
  playback test that uses them) write the private keys. The web emulator's
  configuration needs the same check.
- The regression test (`tests/esp_at/at23_regression.c`) covers the commands
  and the replace-on-trigger rule.

## Factory reset and other stock commands

- `AT+SYSRESTORE` erases NVS, and with it `uzenet/link` and the player names.
  After it, UzeNet setup must be redone. The certificate is in raw
  partitions, so it may survive. On 2026-12-19 `CIPSSLCCONF` printed "NO CERT
  FOUND" right after a SYSRESTORE, but that ESP's setup had already failed,
  so the cause is open (bench question 4).
- `AT+SYSFLASH` from another program can overwrite the certificate
  partitions. Nothing here protects them.
- Surviving a factory reset would mean keeping the record in its own flash
  partition beside the certificate. That is possible, but not in this first
  version.

## Bench questions (before building)

1. How to close a running stock connection from our task. The connect and
   close functions in libesp8266_at_core.a are static. Candidates:
   - the `+++` exit path (we already wrap
     `at_transparent_transmit_preprocess`);
   - running `AT+CIPCLOSE` / `AT+CIPSERVER=0` through the existing
     `at_cmd_parse` wrap;
   - posting the AT task's own messages.

   Also confirm that the socket task does not re-arm the reconnect timer for
   the stock link after the close.
2. How to apply CIPSSLCCONF, CN, SNI, CIPMUX and IPv6 in RAM only: internal
   setters, or the command handlers with SYSSTORE held at 0 for the call.
3. Whether the AT core exposes the current SSL type, indexes, CN and SNI, so
   `AT+UNLINKSAVE` and the migration can copy them. Otherwise
   `AT+UNLINKSAVE` takes them as parameters.
4. Does `AT+SYSRESTORE` erase `client_cert` / `client_key` / `client_ca` on
   this core? Test on a scratch module.
5. Flash: the deferred-link bench build had 154,048 bytes free. Check the
   1 MiB single-slot build.

The ESP32-C3 build (`un_c3.h`) uses the same namespace and record; the same
design applies.
