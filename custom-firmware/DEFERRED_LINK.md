# Deferred saved link (2026-12-19, bench build, not on hardware yet)

Superseded by UZENET_LINK.md (design, 2026-12-20): a UzeNet-only saved link
that never starts at power-on, replacing the deferral setting.

Implemented as `CONFIG_UN_DEFERRED_LINK` (`tools/build_firmware.py
--deferred-link`): `firmware/un_saved_link.inc`, pulse detector
`include/un_saved_link.h`, host test `tests/test_saved_link.c`.

    AT+UNLINK?       +UNLINK:<deferral 0|1>,<state>
                     state 0 none saved, 1 held, 2 started, 3 start failed,
                     4 started at boot (deferral off), 5 starting
    AT+UNLINK=1      hold the saved link from the next boot (NVS uzenet/linkdefer, default)
    AT+UNLINK=0      start it at boot again, as stock esp-at does
    AT+UNLINK        start the held link now: OK, then "\r\n>" and passthrough
    PA7 start pulse  low 150..400 ms after 100 ms high: same as AT+UNLINK

Bench build `build/dist/deferred-link-20261219` (with --data-liveness
--beacon-inactive-seconds 10, as the release): 763,456 bytes, 154,048 free.
The linked ELF routes at_nvm_init through `__wrap_at_trans_client_init`, and
every `xTimerCreate` call through `__wrap_xTimerCreate`.


Goal: an ESP with a saved UzeNet link (`AT+SAVETRANSLINK`) boots into plain
AT command mode, so software that never sends `+++` works. The saved link
starts only when the Uzebox asks for it with a PA7/GPIO0 pulse. Games never
need to know the server: the host, port and SSL setting stay in the ESP.

## How esp-at v2.3.0.0_esp8266 starts the saved link

From `libesp8266_at_core.a` (disassembled with xtensa-lx106-elf-objdump) and
the open `main/app_main.c`:

1. `app_main` calls `esp_at_module_init` (line 115). Inside it,
   `at_nvm_init` (at_init_para.c.obj) reads the 144-byte saved-link record
   with `at_nvm_trans_config_get(buf)` and, if one exists, calls
   `at_trans_client_init(buf)`.
2. `at_trans_client_init` (at_ipCmd.c.obj) does no networking:
   - `at_set_transmission_mode(buf[0]==1 ? 3 : 0)`. Mode 3 is why CIPMODE
     reads 1 after the escape.
   - It returns early unless the mode is non-zero, `buf[1]==0`, a host is
     present (`buf+4`, 64 bytes) and the socket type (`buf[2]`) is known.
   - It fills the static link record `s_plink`: type, host, remote port
     (32-bit at 68), UDP local port (32-bit at 72), keepalive (u16 at 76) and
     state 4. It prints
     "domain %s".
   - It calls `trans_config_reinit`. That posts message type 10 to
     `at_recv_cmd_queue` (the AT task enters passthrough, as a bare
     `AT+CIPSEND` does), prints "\r\n>" and sets
     `at_transparent_transmit_tcpip` as the UART data handler.
3. `app_main` then calls `esp_at_net_cmd_regist` (line 137), which creates
   `at_socket_task`. The task creates a FreeRTOS timer named "reconnect"
   (callback `at_reconnect_timeout_cb`, period from
   `at_get_transmit_reconnect_interval`). It starts the timer only if
   `at_get_transmission_mode() & 2`.
4. The timer callback waits for station state 2 (got IP), or AP mode. It then
   calls `at_socket_client_trigger_event(link, 5, s_plink)`, which connects.
   Until then it re-arms itself. After a drop in passthrough, the socket task
   re-arms the same timer.

`at_trans_client_init` is defined in at_ipCmd.c.obj and called from
at_init_para.c.obj, so `-Wl,--wrap=at_trans_client_init` intercepts the boot
call. `xTimerCreate` is an undefined reference in at_ipCmd.c.obj, so
`--wrap=xTimerCreate` can capture the "reconnect" handle. The connect function
and the timer handle are static and cannot be linked to directly. The overlay
already wraps `at_cmd_parse` and `at_transparent_transmit_preprocess` this
way (tools/apply_overlay.py).

## Hook design

- `__wrap_at_trans_client_init(buf)`: when deferral is enabled, keep a copy of
  the 144 bytes (or re-read them later with `at_nvm_trans_config_get`) and
  return without calling the real function. When it is disabled, call it:
  today's behaviour.
- `__wrap_xTimerCreate(name, ...)`: call the real function. If `name` is
  "reconnect", keep the handle.
- On a start request: `__real_at_trans_client_init(buf)`, then
  `xTimerStart(reconnect, 0)`. This repeats boot steps 2-4 in order. Run it
  in the UN task, not in the 5 ms "un-gpio" timer callback:
  `trans_config_reinit` blocks on a queue send (portMAX_DELAY), which the
  timer service task must not do.
- Start request: a PA7 low pulse longer than the entry pulse, for example
  150-400 ms. `un_trigger_sample` (src/un_session.c) drops any low phase
  over 100 ms, so released firmware ignores it, and the 20-100 ms entry pulse
  keeps its meaning. Arm only after a stable high period, as for entry.
  Never hold GPIO0 low across an ESP reset: that selects the ROM bootloader.
- Enable flag: a persistent setting, for example an `AT+UN...` command
  handled in the existing `at_cmd_parse` wrap. Default: off (boot behaviour
  unchanged), so games that expect a tunnel at boot keep working until
  they send the pulse.

## Effects elsewhere

- With deferral on, CIPMODE reads 0 at boot even though a link is saved.
  UN_TOOL (2026-12-19) sends `AT+UNLINK` when it finds no SSL socket, both
  in its startup check and after each reset in certificate setup and
  Repair. Older firmware answers `ERROR`, which changes nothing there. The
  Repair screen shows the power-on setting (`AT+UNLINK?`) and toggles it.
- Games on the saved tunnel (uzenet_boot_client.c, in UzenetRadio,
  Backgammon, Contra, WormHole and uzenet-uzebox-client) pulse PA7 low for
  12 frames (200 ms) while no pong has come. `UzenetBootWaitForLink` pings
  for a 20-frame first window with no pulse, so a running link costs
  nothing, then pulses before every third window. The Radio's own link
  state pulses from 0.5 s into each 1.5 s. No pulse comes at the start: the
  link stage can begin just as an ESP reset ends, and GPIO0 low then selects
  the ROM bootloader. A repeat covers a pulse sent before the ESP finished
  booting (the sampler starts with the UN task). Pulses are harmless on
  older firmware and while the link runs.
- The UN session runs over the saved link (Barbarian and the other
  un_minimal games). An entry pulse while the link is held starts it first,
  and the entry waits for passthrough, a failed start, or 500 ms
  (`unsl_entry`); the game allows 2 s for its whole entry handshake. These
  games need no change.

## Open questions for the bench

- Whether the AT task handles message 10 cleanly when it arrives long after
  boot, while idle in command mode. At boot it is queued before the AT task
  first reads its queue.
- The `s_plink` writes are unlocked. The socket task reads link records in
  its select loop. The link is not open at trigger time, but confirm that
  nothing races.

## Bench results (2026-12-19)

- Holding the link at boot works: `AT+UNLINK=1`, `AT+RST` gives command
  mode with Wi-Fi up, no tunnel, `+UNLINK:1,1`.
- Starting it reboots the ESP, both from `AT+UNLINK` (after `OK`) and from
  the PA7 pulse, in under a second. Moving the start onto its own 3584-byte
  task (the stack the boot start gets) did not help; it is kept anyway, so
  the stock code runs on the stack it gets at boot.
- The crash recorder (`un_crash.inc`) found it: after `AT+UNLINK`,
  `+UNCRASH:7,1,9,0x4023138c,0x3ffe9071` is a LoadStoreAlignment exception in
  `at_trans_client_init`, a 16-bit load of the record's +76 field. Our copy of
  the record was a byte array at an odd address; boot passes an aligned one.
  Fixed by aligning `un_link_record` to 4 bytes. Reset reason 7 (watchdog) is
  normal here: this SDK restarts through the watchdog for panics and
  `esp_restart` alike.

## Emulator (cuzebox-ex) follow-ups

The ESP model in cuzebox-ex needs to answer the new commands, or UN_TOOL and
games that use them will see `ERROR` in the emulator:
- `AT+UNLINK?` / `AT+UNLINK=<0|1>` / `AT+UNLINK`, and the PA7 start pulse
  while deferral is on (hold the modeled tunnel until then).
- `AT+UNCRASH?`: the emulator has no RTC memory; answer
  `+UNCRASH:1,0,0,0x00000000,0x00000000` (power-on, nothing recorded), and
  `OK` to `AT+UNCRASH`.
- RTC memory in general: anything that relies on data surviving an ESP reset
  (crash record, diagnostics pages, any future carried-over time) has no
  model in the emulator.
