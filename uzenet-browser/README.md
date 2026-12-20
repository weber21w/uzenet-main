# Browser gameplay

## Web UzeSpy lobby (`/spy/`)

`uzenet-site/spy/` is the web version of UzeSpy: the same lobby chat and room
list as UzeSpy on a Uzebox, laid out for a browser. It uses `/browser/ws` with
protocol `uzespy-v1`. The bridge logs in to Room as `UZESPY00` with a temporary
certificate, exactly like hardware UzeSpy, and then speaks JSON to the page:

- page → bridge: `{"op":"chat","chan":0-7,"text":...}` and `{"op":"rooms"}`;
- bridge → page: `connected`, `chat` (with the sender's display name looked up
  on the server), `rooms` (`source` `classic` for RSVP rooms, `relay` for
  UART-v4/browser matches), `rooms_error` and `error`.

The page never writes raw Room bytes, so it cannot reach other tunnels or Room
commands. Chat is plain printable ASCII, 1–240 characters, 5 messages per 10
seconds; room lists at most once per second. Chat goes through tunnel 0 and the
`uzenet-uzespy` sidecar, so hardware UzeSpy, emulators and the page share one
lobby. The room list combines matchmaking `LIST` (classic) and `UB_LIST`
(relay); private matches stay hidden. Seeing relay matches needs
`gameplay.use` in addition to `matchmaking.use`.

Lobby tabs need a signed-in account with `room.use` and `chat.use`; guests are
refused. Each account may have one lobby tab, tracked apart from gameplay, so a
player can chat in `/spy/` while playing in `/try/`; up to 32 lobby tabs share
the server. Permissions and the session are rechecked every 10 seconds. The
bridge sends a Room link ping every 15 seconds because Room closes non-gameplay
connections after 30 quiet seconds.

`test_uzespy_gateway.py` covers the translator. `test_uzespy_lobby.py` runs real
Identity, Room TLS and the chat sidecar: names, chat fan-out, input checks, rate
limits, both room lists, one tab per account, the idle keepalive, revocation and
cleanup. For page work, `python3 uzespy_fixture.py 18850` serves the site, API
and bridge locally; open `http://localhost:18850/fixture-login` (a second test
player chats and holds a match open).

UNOS build 4 uses `unos-v1` on `/browser/ws`, with provisioned transparent UART
bootstrap and private Room tunnel 9. It requires a signed-in account with
`room.use` and `ssh.use`; guests are rejected. The adapter accepts UNOS's exact
223722 baud (also optional 298295), its station-MAC query and CIPSEND. A reset
reopens the local UART without leaving the authenticated browser connection.
See `../client-programs/UNOS/REMOTE_GUI.md`. The matching WASM, `uzenet.js` and
bridge must be deployed together; the preexisting game packet path is unchanged.
The tested build is deployed separately at https://uzenet.us/try/unos/.
Selecting UNOS in the main library opens that page. Its WASM/source bundle and
client script are independent of the existing game emulator assets. The live
bridge received only the UNOS route/permission additions. Local chat/recovery
changes in this working tree were not included in that deployment.

`/try/` runs CUzeboxEX locally in the browser. Upload your own ROM, enable audio,
sign in through Account, and click Connect online before choosing UzeNet in the
game. Players need matching game builds and either separate accounts or enabled guest access. ROMs/saves stay
in browser storage; clearing site data deletes them. Keep the game tab visible.

### Returning to the title and rematching

The packet bridge advertises `reset: true` in its connected response. When a
game pulses ESP reset, the page sends the one-byte WebSocket record `03` and
temporarily stops the local firmware endpoint. The bridge sends Room `UR_CLOSE`,
waits for `UNCX`, discards its old ticket/key, and replies with
`{"status":"reset"}`. The page then re-enables UART entry for the next match.
Old packets are ignored during reset and rejected against the next match's
identity afterward. The WebSocket, authenticated player and guest quota remain
unchanged. Explicit Disconnect, ROM changes and page closure still disconnect.

Deploy the browser services with `install.sh`, `try/uzenet.js` and the
cache-versioned `try/index.html` together. Room must acknowledge `UR_CLOSE` with `UNCX`. Older bridges without
the reset capability retain the manual Connect online behavior. This change
does not require a new emulator WASM build.

`test_bridge.py --packets --guests` and `test_bridge.py --packets` cover two
rematches with actual Room TLS/UDP and stable player identities; the browser
status test covers reset signaling and suppression of duplicate resets.

Online support targets custom UzeNet UART protocol v4. It is not an arbitrary
ESP AT-command emulator. The browser models PA7 entry/ACK and receive readiness,
and runs the shared firmware endpoint, input history, delay negotiation and
pacing locally in WebAssembly. UART exchanges stay inside the browser. An
authenticated same-origin WebSocket carries Room control and relay packets to
the server, which owns the TLS connection and fixed-destination UDP socket.
Browser sockets cannot perform native UDP hole punching; native and hardware
clients retain their existing transport options. Network quality and browser
CPU scheduling still affect gameplay. Physical hardware interoperability still
requires a separate test.

The local adapter also accepts the provisioned-link bootstrap used by AmoeNet:
`+++`, `AT`, `AT+UART_CUR` at 9600/57600/115200 (8N1), and `AT+CIPSEND`.
UART byte timing follows the AVR divider. Other AT commands return ERROR;
Wi-Fi setup, certificate provisioning and flashing are not browser features.
This bootstrap is separate from SFA2's direct PA7 entry path.

The bridge remains necessary for browser-to-browser matches. Both connections
use the same Room relay as hardware, preserving authentication, matchmaking,
input retention and disconnect handling. The older `uzenet-emscripten-bridge`
module implements a different TCP-to-Unix-socket service protocol; it is not
required by `/try/`.

The source baseline is weber21w/cuzebox-ex revision
`d62c1f2bdced837db42538daf1d9f46cf368f102`, plus the browser UART overlay and `speed_hints.patch`.
`/try/build.json` records the revision and file hashes; `/try/source.tar.gz`
contains the complete emulator source used to build the GPLv3 download.
No game ROMs are included.

## Build

Use a clean Git checkout at the recorded revision, Python 3, make, and activated
Emscripten 6.0.12:

```sh
python3 uzenet-browser/prepare_emulator.py build/browser-emulator-source
make -C build/browser-emulator-source TSYS=emscripten -j4
python3 uzenet-browser/package_web.py build/browser-emulator-source
make -C uzenet-browser
```

The overlay embeds Bootloader 5.0.13 from `bootloader5/`; its source and build
instructions accompany the web source archive. This retains the SD and
application handoff fixes required by games that bootload appended ROM records,
including MegaDoom. To rebuild that image, use AVR GCC and run
`make -C uzenet-browser/bootloader5/default` before preparing the emulator.

The overlay changes only Emscripten compilation. Never overwrite a native source
checkout with this build directory. Update the revision only after repeating
both emulator and networking tests.

## Install

After the core server is installed, `sudo bash uzenet-browser/install.sh` builds
and installs the adapters, adds Caddy routes for `/browser/ws` and
`/browser/packets`, and starts `uzenet-browser.service` and
`uzenet-packets.service`. The core installer also invokes this step when the
module is present. Publish the generated `uzenet-site/try/` files to the existing
site root. Allow TCP 8443 in the cloud firewall for direct TLS gameplay. The service reads the
existing `/etc/uzenet/api.env` and runtime CA; it does not replace credentials.
The source bundle includes the browser assets and adapter source.

### Native gameplay forwarding

Current browser firmware uses `wss://<site-host>:8443/browser/packets`, served
directly by `packet-frontend` with TLS 1.2 or newer. The same process retains
loopback port 8766 for cached clients using the Caddy route. libwebsockets handles
TLS, framing, fragmentation and ping/pong;
its event loop also watches the connected Room UDP socket. Packet validation,
HMAC generation/verification and forwarding run in C. There is no Python call,
IPC hop, allocation in our packet queue, or fixed polling sleep per gameplay
packet. Each connection has a bounded output queue; a slow receiver is closed
with a reason rather than accumulating an unbounded backlog.

Python retains account/guest authentication, temporary certificate provisioning,
Room TLS matchmaking, reset acknowledgement and permission/revocation checks.
These infrequent operations use a mode-0600 Unix control socket in the service's
private `/run/uzenet-browser` directory. The native process receives Room traffic
keys over that socket and redacts them before sending tickets to the browser.
No client can select a UDP destination. Origin, CSRF, guest policy, session
limits and rematch identities retain their existing behavior. Coarse traffic
counters reach the audit service every ten seconds; the final partial interval
may be absent after a disconnect.

`/browser/ws` remains available for legacy UART clients, radio and FujiNet.
Old cached pages may still use its Python packet path; reload `/try/` to select
the native endpoint. The page does not silently fall back if the native service
is unavailable. No emulator WASM or cartridge change is required.

`test_native_frontend.py` checks packet-rule equivalence, origin rejection,
control denial, ticket redaction, fragmentation, reset, forged MACs and cleanup
over both plaintext loopback and certificate-verified TLS. Direct connections
use their socket peer address and ignore client-supplied forwarded-IP headers.
`test_bridge.py --native` exercises real Identity/Room TLS/UDP, gameplay and two
rematches; `--guests` and `--mixed` exercise guest policy. The existing legacy
tests remain in `make test`. Build dependencies include libwebsockets, json-c,
OpenSSL and pkg-config.

`profile_native_frontend.py` compares real WebSocket/UDP loopback traffic against
the previous Python forwarding loop, with each server in its own process.
On the development WSL host (2026-10-24), two clients at 80 packets/second total
measured median/p99 RTT of 6.09/8.75 ms for Python and 0.78/2.16 ms for C.
Eight clients at 800 packets/second measured 3.97/8.87 ms and 1.99/3.59 ms,
respectively. All 4,400 packets per implementation arrived. These are transport
benchmarks, not WAN gameplay latency predictions. Room rate limiting and
reliable-channel retry/batching can still dominate gameplay delay.

Deployed to uzenet.us on 2026-10-24. Server-local comparisons measured median
RTT of 5.34 ms (Python) versus 0.52 ms (C) for two clients, and 3.35 ms versus
1.29 ms for eight clients. `test_live_native.py --confirm-live-guests` then
passed through public WSS with distinct temporary identities, 240 matching
inputs per player, a rematch and a healthy connection past the heartbeat
interval. A full AVR browser test from the development IP was blocked by the
existing hourly guest quota; these public results are protocol-level tests.
Deployment backups and the manifest are under
`/home/ubuntu/releases/native-packets-20261024/backup`. The deployment retained
the live player-name update and current emulator asset cache version, and did
not replace Room, ROMs, WASM or the legacy firmware library.

The direct TLS listener bypasses Caddy for gameplay packets. Caddy still serves
the website and legacy services. Configure `UZENET_PACKET_TLS_PORT`,
`UZENET_PACKET_TLS_CERT` and `UZENET_PACKET_TLS_KEY` together to enable it;
omitting all three retains loopback-only development operation. The installer
uses port 8443 and the existing protected `/etc/uzenet/server.crt` and
`server.key`. Certificate renewal restarts the packet service to load the new
certificate, disconnecting active gameplay sessions at renewal. A custom port
also requires changing the browser URL in `uzenet-site/try/uzenet.js`.

Direct TLS backend deployment is staged on uzenet.us under
`/home/ubuntu/releases/direct-tls-20261024`, with guarded backups. TLS forwarding,
two guest identities, gameplay and rematch passed against the running listener
through loopback with verification of the public certificate. The public page
has not yet switched: the Lightsail TCP 8443 rule needs a refreshed AWS login.
After opening that port, verify from outside the VM before running the staged
`publish-direct-tls.py`. The legacy proxy remains available throughout.
The local registered-player integration and legacy guest tests passed; the
combined native/guest suite currently fails during legacy radio bootstrap and
still needs investigation. The isolated native TLS and live guest gameplay
tests pass independently.

Use one adapter process: its startup cleanup revokes stale browser credentials.
Limits are eight concurrent sessions, one per account, ten connections per hour,
and two hours per session. Temporary client certificates never enter the browser
and are deleted on disconnect. Origin, session, CSRF, active status, and gameplay
permissions are checked; revoked permissions/devices expire within ten seconds.

## Local firmware transport

New pages negotiate `packets-v1`; older cached pages may still use `uart-v4`.
Binary records begin with `1` for a 25-byte Room open request / 68-byte ticket,
or `2` for a 48–72-byte relay packet. The bridge accepts only one open request
per connection, and only packets belonging to that connection's assigned match,
peer and protocol. There are no browser-supplied destination addresses.

The gateway terminates UDP authentication at the authenticated WebSocket:
ticket traffic keys and packet MAC fields are zeroed before entering the
browser. Incoming UDP MACs are verified first; outgoing packets are sealed with
the server-held traffic key. The browser adapter's zero-MAC implementation is
exclusive to this transport and rejects non-redacted keys. Native and physical
firmware crypto is unchanged. Packet sizes, traffic rate and WebSocket queues
are bounded. Production access uses the existing HTTPS/WSS origin.

Firmware timers use monotonic real time; UART byte timing and GPIO handshakes
use emulated CPU time. Networking remains serviced while the emulation is
paused. ESP reset or disconnect clears the endpoint and closes the reservation.
Automatic delay negotiation measures the browser path, rather than the former
server-local endpoint path. SFA2 still uses confirmed-input lockstep, not rollback.

SFA2 must finish queuing each UART request before composing the next picture.
Its seven-byte usable TX ring cannot hold a complete EXCHANGE record at once;
leaving the closing delimiter for a later render pass delayed the firmware's
reply even with a local endpoint. The fixed ROM queues the remainder with
interrupts enabled, without waiting for a network response.

Local validation on 2026-10-22 measured 59.0 gameplay updates/second in two
Edge browser instances with 20 ms of added reply delay, 60 Hz video, and no
repair notices. A browser against native Linux CUzeboxEX measured 59.9–60.0
updates/second and completed movement/attack exchanges with no network error.
The AVR scanout test passed 5,123 UART cases with unchanged pixel timing and
valid SPI transfers. These are controlled tests, not a guarantee for every
network or browser. Physical hardware has not been retested.

The corresponding SFA2 ROM SHA-256 is
`b63a714c3a306da6850286688d0bebfbe6acc6f0322ae06b35f508e74439d715`.
It uses 61,436 of 61,440 application flash bytes; static SRAM is unchanged.
Both players need this same game build. The update is in
`client-programs/SFA2.uze` and the game's `default/SFA2.uze`.

### Deployment: local firmware, 2026-10-22

uzenet.us serves this browser build and SFA2NET1 build 3. Two anonymous Edge
contexts downloaded the published ROM, matched, selected characters and played
combat through the public server at 58.5–58.6 gameplay updates/second and about
60 Hz video. Both negotiated four frames of input delay. Neither reported a
desync; peer departure displayed an error and restored the title. This used
two contexts on one PC, not two physical consoles or geographically separated
players. Refresh both pages and reload SFA2 from the library after updating.

The deployment replaced only the browser bridge, added `packet_gateway.py`,
published `/try/`, and added a ROM release. It restarted only the browser
service. Existing ROM releases were retained. Backups and the checked deployment
manifest are in `/home/ubuntu/releases/browser-local-firmware-20261022`;
the previous page is `/opt/uzenet/uzenet-site/try.before-local-firmware-20261022`.
To roll back the transport, restore `bridge-before.py` and that page, then
restart `uzenet-browser`. Select the previous ROM through release management
if reverting the game too; do not restore the account database over new activity.

## Validation

`make -C uzenet-browser test` needs Python websockets (10–13), OpenSSL and a C
compiler. Distribution packages may be older (Ubuntu 22.04 has 9.1): run
`make test-env` at the top once, and the top-level `make test` uses its `.venv`. It uses temporary accounts and a Room test identity seam, and checks
origin/CSRF rejection, two real WebSocket/TLS/UDP sessions, 120 matching inputs,
and credential cleanup. It does not contact the public server.

The upstream `tools/test_web_build.js` checks startup, audio, ROM loading, menu
preferences and persisted storage with Playwright. `browser_fixture.py` and
`test_web_game.js` exercise a locally supplied SFA2 ROM in two Edge contexts;
they create no real accounts and must not be used as public services.

`test_packet_gateway.py` checks MAC domains, malformed records and session
isolation. `test_bridge.py --packets` exercises the local firmware protocol
against real local Identity/Room services; add `--guests` or `--mixed` for guest
policy checks. The legacy UART tests remain supported.

With `browser_fixture.py` running, `test_web_performance.js` measures video,
gameplay and UART response rates from two actual AVR instances. It defaults to
20 ms of added bridge reply delay before matchmaking, so delay negotiation sees
that path. Set `EXTRA_RTT_MS=0` for the local baseline. It requires at least 55
gameplay updates/sec and zero game network errors or repair notices. The
current harness uses the SFA2 build and symbols under `C:/uzebox-master/demos/SFA2`.


Validated and deployed on 2026-10-20: two local Edge instances of SFA2
(SHA256 `4c656ba363921c1de57625e2aafcf999100b3116a352baa37482bce99bd845dd`)
completed matchmaking and character selection and reached combat with both
network error fields zero. The public server separately passed 120 paired
input steps using real Identity authentication and temporary certificates;
all temporary accounts were removed. Public /try startup and deployed hashes
were verified. This is not a hardware interoperability or Internet latency test.

`test_live.py --confirm-test-accounts` is an explicit administrative test:
run on the installed server with its API environment loaded. It creates two
short-lived accounts, checks the public relay, then deletes those exact accounts.
Do not run it unintentionally against production.

Deployment: `/opt/uzenet/uzenet-browser`, `uzenet-browser.service`, loopback 8765.
The previous Caddy config and /try page are backed up under
`/var/backups/uzenet/browser-20261020`. The deployed source is under
`/home/ubuntu/releases/browser-20261020/uzenet-core`. To roll back, stop/disable
the browser service, restore that Caddy file and previous /try directory, validate
Caddy, and reload it. No Room restart is required.


Browser/native interoperability was validated on 2026-10-20 using
`mixed_fixture.py` and `test_mixed_game.js`. The fixture runs real local Identity
and Room services with distinct certificate identities, one native Linux
CUzeboxEX under WSL using its full ESP8266 implementation, and one Edge browser
using the deployed browser build. Both load the same SFA2 ROM. Matchmaking,
player information exchange, character selection and combat succeeded.
Twenty alternating movement/attack sequences per player caused visible damage;
both games ended the test in combat at clock 65 with network error zero. The
browser received 31,553 UART bytes. No emulator or server fix was needed.
This test did not exercise the Windows executable, physical hardware or WAN
conditions. Results and binary/ROM hashes: `build/mixed-browser-native-result.json`.
The fixture uses private test data and does not touch production accounts.

Loading speed hints: `prepare_emulator.py` also applies `speed_hints.patch` to
the pinned upstream checkout. This adds the same hardware-safe AVR markers as
the native emulator, including bounded browser bursts and normal-speed restore.
The UART overlay remains intact. The browser speed smoke test measured
49 / 98 / 48 frames in 800 ms for normal / fast / restored operation.
Run `tools/test_web_speed.js` from the emulator checkout to repeat it.

## Gameplay web menu policy

`web_ui.patch` fixes the 18-column memory-view layout limit and hides Tools in
Emscripten builds, including alternate window-opening paths. Screenshot file
writes and screenshot shortcuts are disabled so repeated requests cannot fill
MEMFS with BMP files; input tracing cannot be armed. This does not impose a
general browser memory quota on ROM uploads or other browser features.
Disabled Netplay is omitted from the bar, with the remaining columns packed
correctly. Uncompiled native tools use disabled buttons. Interlace uses one
selector: .UZE HINT / OFF / DETECT / FIELD (60HZ) / WEAVE. Existing config/API
mode and presentation fields are retained; DETECT uses field presentation.
The public source link goes to the upstream GitHub repository; the exact GPL
source archive remains separately available beside it.

## Guest browser play

Admin > Official releases > access settings provides two default-off options:

- Enable Play as guest in the browser.
- Allow guests to play registered players (including real Uzebox users).

The first option exposes Play as guest on /try/. Every connection receives its
own temporary identity and server-held certificate; no shared password or guest
account is used. The second option puts guests in the registered matchmaking
pool, including native emulators and physical consoles running compatible games.
With it off, Room isolates guest matches, including explicit seat joins. Games
containing guests are unrated. Guests cannot download private ROMs, submit scores,
or use account, administration, chat, or other service permissions.

The bridge checks policy every ten seconds and disconnects guests when either
setting changes. Guest sessions last at most two hours, with eight total browser
sessions including handshakes. Admins can set new guest connections per IP per
hour from 1 to 1000 (default 30). This allowance is shared behind a router and
resets on each UTC hour boundary; closing a tab does not refund it. The rejection
message gives the limit and reset time. Changing the quota preserves active
matches and existing hourly counts; signed-in players bypass this guest quota.
Disconnect removes certificates and disables the identity immediately. Disabled
identity records remain for up to a day to avoid reusing active Room reservations;
expired records are removed on the next guest connection or bridge restart.

Closing a browser session sends Room's authenticated `UR_CLOSE` command before
revoking its certificate. Waiting seats are immediately excluded from matchmaking;
active peers receive an end notification. An interrupted connection still has
Room's bounded expiry as a fallback. Driving the emulated ESP reset pin PD3 low
also closes the browser session, so a game's Cancel/exit path releases its match.
Click Connect online (or Play as guest) before starting another online game.

The 2026-10-22 SFA2 regression covers unmatched cancellation and retry, two-browser
matchmaking, character selection, combat, peer departure, and offline startup.
Both error paths restore the title. SFA2 releases the controller latch after
haptic output and keeps its status raster active until asset loading takes over.
The fixed ROM SHA256 is
`42ce9f7ece2c6ffd6ba73e0e27001b33aecb36eba3c3e322582a33a5058ae0a1`.
`test_bridge.py --guests` also leaves an unmatched room before pairing two fresh
players and checks that an active peer's departure ends the match promptly.

Deploy API, Identity, Room, browser bridge (including guests.py), and website
changes together. Restart Identity, Room and browser bridge after installation;
restart the API after its update. Old Room builds do not enforce guest pools:
keep guest access disabled until all components are updated. No ROM or emulator
rebuild is required. Public ROM download access remains a separate setting.

Regression checks: test_guests.py tests policy authorization and identity lifecycle;
test_bridge.py, test_bridge.py --guests, and test_bridge.py --mixed exercise real local Identity, two
WebSocket sessions and Room TLS/UDP gameplay. Room test_browser_guests.c checks
both pool directions and mixed-player eligibility without physical hardware.

## Guest deployment and diagnostics (2026-10-21)

Guest play and guest/registered matchmaking are enabled on uzenet.us. All nine
core services were checked active after deployment. Two public anonymous
WebSocket sessions completed matchmaking and 120 matching gameplay input steps.
Local tests cover separate pools in both legacy Room and custom-firmware relay
matchmaking. Physical-console interoperability was not retested for this change.

The /try/ status line decodes validated UART error replies without modifying the
bytes sent to the game. It preserves the last error after disconnect and shows a
waiting notice after ten seconds without a reply. This distinguishes waiting
for a compatible ROM/player from desync, session end, or synchronization timeout.
`node uzenet-browser/test_web_status.js` verifies those messages and byte fidelity.
`test_live_guests.py --confirm-live-guests` explicitly tests the public server;
it creates two temporary guest sessions and closes both afterward.

Deployment backups are in /home/ubuntu/releases/guests-20261021 on the server:
source-before.tar.gz, identity-before, room-before, and accounts-before.db.
The staged API and Room retain the previous live baseline plus guest changes;
unrelated pending updater and output-throttle edits were not included. For a
rollback, disable both guest settings first, stop browser/Room/Identity, restore
the backed-up source files and binaries, and restart those services plus their
enrollment, radio, ROM, score, and Lichess dependents. Restore settings rather
than replacing the account database, which may contain newer user activity.

The browser build includes pointer_coords.patch. SDL2 button events use a cached
mouse position, so the page refreshes it from each button event before SDL handles
the click. This prevents wrong-menu clicks after a status message or page layout
moves the canvas. pointer_hit.patch makes MicroUI validate the current position
when pressing instead of activating a stale hover. The source bundle contains
both patches, test_web_pointer.js and tests/gui/pointer_regression.c.

## Browser game library and controls

`/try/` reads the existing `/api/roms` catalog. In Admin > Official releases,
add a game with its Room ROM ID, increasing build number, title and complete
`.uze` or `.hex` file. Published releases appear in the game selector; replacing
or unpublishing a release also updates the library on the next page load.
Enable public ROM downloads to let guests use it. Private releases remain
protected by the catalog's existing authorization. Uploading a personal ROM is
always available and keeps its bytes in the browser.

The catalog accepts files up to 256 MiB by default, including appended assets.
`UZENET_ROM_MAX_BYTES` can set a lower limit. The installer upgrades the old
8 MiB and 64 MiB defaults. Browser emulation still filters out files larger
than 64 MiB; larger releases remain available as downloads. Downloads show
progress and must match the catalog size and SHA-256 before loading. A ROM
change disconnects an existing online session. Browser storage quotas may
prevent saving a large ROM, but it can still run for the current session.

The page has an explicit Fullscreen button. Saved desktop fullscreen settings
are ignored in web builds, and exiting fullscreen restores the page position.
Click the game to focus keyboard input. Empty web input configurations get a
P1 keyboard/gamepad and a P2 gamepad; existing custom bindings are retained.
Controller assignments are reapplied after CPU resets and ROM changes. Escape
can exit browser fullscreen without quitting the emulator.

`tools/test_web_controls.js <web-directory-or-URL> [HapticDemo.uze]` verifies
keyboard defaults, optional AVR input, saved settings and fullscreen layout.
`node uzenet-browser/test_web_library.js` covers multiple games, integrity
failures and personal uploads. Both tests accept `WEB_BROWSER=firefox`;
otherwise they use installed Edge. The catalog regression also uploads and
downloads a UZE with assets larger than the former 8 MiB limit.

### Library deployment (2026-10-21)

uzenet.us now publishes SFA2NET1 build 1 (45,094,400 bytes, SHA-256
`790b7ad55053b3a6bb67eab7afebb92ad907966ae0385661a9a4878bcc0318f9`).
Public downloads and both guest-play settings are enabled. Anonymous download,
SFA2 startup, keyboard defaults and guest connection without fullscreen passed
on the live page; pointer checks passed at normal and scaled sizes. Linux Firefox
and Windows Edge passed the local keyboard/fullscreen and library regressions.

Server backups: `/home/ubuntu/releases/browser-controls-20261022/` contains the
previous API, admin page and a database snapshot; the previous browser page is
`/opt/uzenet/uzenet-site/try.before-browser-library-20261022`. The API deployment
changes only the ROM size limit; no unrelated pending backend changes were
copied. Only the API service was restarted; all nine UzeNet services remained
active. To withdraw this game, unpublish its catalog entry. To restore the page,
restore the saved try directory. Do not restore the database over newer user
activity. If reverting the API size limit, restore its environment setting too.

### Radio browser sessions

Radio cartridges (`UZRADIO1`) select `radio-v1`. The bridge creates a temporary
client certificate and opens the existing Room TLS connection; no saved SSL link
is needed in the browser. The emulator handles Radio's guarded AT baud change
locally and forwards only its transparent protocol bytes. `radio_gateway.py`
restricts requests to Radio identification, link ping, and tunnels 1 and 5.
Registered listeners require `room.use` and `radio.use`. Temporary browser guests
receive Radio access while browser guests are enabled. Credentials and guest
accounts are removed on disconnect; authorization is rechecked every ten seconds.

Validation: `python -m unittest test_radio_gateway`, `python test_guests.py`,
`python test_bridge.py --packets --guests`, and `node uzenet-browser/test_web_status.js`
(the Node command runs from the repository root). `radio_fixture.py` plus
`test_web_radio.js` exercises real guest TLS, station lists, FFmpeg audio, and
AVR playback in Edge against a private local fixture.

Radio has its own browser config in `/user/radio.cfg`, selected from the embedded
`UZROMID1UZRADIO1` cartridge identity after a successful ROM load. It starts with
the current general settings and Classic 2X rendering. Later changes are saved
to that profile; loading another cartridge restores `/user/config.cfg`. Both
files persist through IndexedDB with the usual Save preferences button. Native
emulator configuration is unchanged. Run `node uzenet-browser/test_web_profiles.js`
with Playwright to verify defaults, isolation, failed loads, and persistence.

On a successful browser Radio connection, `main_web_restart_radio` resets the
loaded application at its reset vector before enabling the UART link. This
recovers from the cartridge's hardware SSL timeout when the listener takes
time to click Connect. It retains the Radio config and bypasses the resident
SD bootloader. Poker and gameplay connections do not use this restart.

### Immediate independent inputs

Block Attack uses the endpoint's INPUT_SEND/INPUT_READ extension. A complete
UART command services outgoing packets immediately, including when maintenance
already ran in the same millisecond. SEND stores one captured record and may
return one remote record that is already available; it never waits for the
peer. Loss repair and retention acknowledgements run independently of new
input submission, within the existing bounded history window.

Room profile 6 accepts widths 1-4; the gateways validate the wide input's full
56-byte payload and MAC. Install updated Room, gateway, browser endpoint and
matching cartridge together. Other games keep their existing protocols.
`test_endpoint_latency.py` checks UART-triggered sending without a timer tick;
`test_wide_gateway.py` checks native/Python MAC parity and malformed packets.
`package_web.py SOURCE OUTPUT_DIRECTORY` can stage artifacts without replacing
the website files. Builds in `build/latency-release/` have not been deployed.

Room's OOB limiter permits four-packet jitter bursts while retaining its
50-packet/second sustained limit. This avoids rejecting paced metadata that
arrives in a burst. Independent game inputs do not use that OOB channel.
# Browser match chat

The play page includes a browser-only chat panel for `uart-v4` and `packets-v1`
matches, including the native packet frontend. It uses a separate same-origin
`/browser/chat` WebSocket; no chat commands or text enter the ROM or firmware
UART. Match membership comes from the Room TLS ticket, and display names come
from authenticated accounts. Messages are transient and are not logged.

Chat requires `chat.use`, `room.use`, and `gameplay.use`. Guests remain excluded.
Chat becomes available after a match is assigned; there is no global lobby or
in-game chat. Native/hardware players cannot see these browser messages.
Leaving a match clears the panel. Disconnecting gameplay revokes chat access.
Messages are limited to 240 characters and five sends per ten seconds.

Deployment requires both the updated browser bridge (including
`browser_chat.py`) and site assets (`chat.js`, `uzenet.js`, `index.html`).
`install.sh` adds the `/browser/chat` proxy route and installs the new module;
`package_web.py` retains the panel when rebuilding the site. Restart the bridge
when deploying. No emulator rebuild or ROM change is required.

Local checks: `python3 test_browser_chat.py`, `python3 test_bridge.py --native`,
and from the repository root `node uzenet-browser/test_browser_chat_ui.js`
(requires Playwright/Firefox; `CHAT_TEST_BROWSER` can select its executable,
or set `CHAT_TEST_EDGE=1` to use installed Edge).


### Cartridge bootstrap link probes (2026-12-20)

Before PA7 game entry, an authenticated browser transport answers the standard
raw `0x37` link probe with `0x38`. The binary probe does not enter the AT text
buffer; digit 7 inside an AT command is preserved. UART v4 payloads and Radio
retain their byte paths. This fixes Contra build 5 failing with NETWORK STOPPED /
CHECK UNTOOL LINK before public matchmaking. `test_bootstrap_probe.py` covers
offline silence, retries, AT/current-baud startup, game payloads and Radio.
The deployed runtime was rebuilt from the exact published source: the baseline
WASM reproduced byte for byte. Two public guest browser clients matched and
entered Jungle through the shipping launcher, with movement/jumping observed.
See `bootstrap-20261220-checks.json`; this is not a full-level timing test.
