# UzeNet main server repository

Canonical repository: https://github.com/weber21w/uzenet-main.
This contains the current server services, website, browser gateway, shared
protocol sources, tests, and deployment tools. The emulator is maintained in
[weber21w/cuzebox-ex](https://github.com/weber21w/cuzebox-ex).
See [repository layout and import notes](REPOSITORY.md) before building or deploying.

## Uze8Ball source and latest ROM

[Uze8Ball sources and build instructions](client-programs/Uze8Ball/) include
all production build inputs. Source pushes automatically build and check a
single padded cartridge. The stable download is
[UZE8BALL.UZE](https://github.com/weber21w/uzenet-main/releases/download/uze8ball-latest/UZE8BALL.UZE).
Copy only that file to SD; 128 KiB SPI RAM is required.

# Uzenet Service Suite Overview

For a separate AWS test environment, follow [UzeNet on AWS Lightsail](AWS_TEST_SERVER.md),
including source packaging, DNS/firewalls, UNTool trust roots, and pairing tests.

For a tested UzeSpy Identity + Room + Radio deployment on Ubuntu Server, see
[`UBUNTU_CORE_INSTALL.md`](UBUNTU_CORE_INSTALL.md) and run
`install-uzenet-core.sh`. Do not use the repository-wide `make install` when
only the UzeSpy core services are needed.

For local multiplayer without the central server—both **same-router LAN** and
**completely offline SoftAP direct play** (no Wi-Fi router required)—see
[`custom-firmware/LAN_ROOM.md`](custom-firmware/LAN_ROOM.md).

The core installer and ISO setup enable HTTPS for both `HOSTNAME` and
`www.HOSTNAME` by default, redirecting `www` to the primary hostname. Configure
DNS for both first, or pass `--no-www` for a single-hostname deployment.

## 📡 Uzenet Service Suite

The **Uzenet** system is a suite of minimal yet powerful C-based services that enable multiplayer games, networked utilities, and streaming media for the Uzebox retro game console and other lightweight embedded clients.

---

## 🧩 Architecture Overview

```
+-------------------------+
|      Uzebox Game       |
|------------------------|
| UART ↔ Uzenet Protocol |
+-------------------------+
           │
           ▼
+-------------------------+       +-----------------------+
|   uzenet-core (firmware)│ <---> |   uzenet-identity     |
+-------------------------+       +-----------------------+
           │                           ▲
           ▼                           │
+-------------------------+            │
|     Network Services    |◄──────────┘
+-------------------------+
│ uzenet-room             │ ◄──> Lobby, Matchmaking, Chat
│ uzenet-radio            │ ◄──> Audio Streamer (FM/MP3/etc)
│ uzenet-lichess          │ ◄──> Lichess Board API sidecar
│ uzenet-zipstream        │ ◄──> On-the-fly ZIP streaming
│ uzenet-lynx             │ ◄──> Web Browser Proxy
│ uzenet-fatfs            │ ◄──> Virtual File System
│ uzenet-sim              │ ◄──> Emulator-Driven Sim Loops
│ uzenet-score            │ ◄──> High Scores + Per-game Elo
│ uzenet-irc              │ ◄──> IRC Gateway
│ uzenet-metrics          │ ◄──> Server Analytics
+-------------------------+
           │
           ▼
+--------------------------+
| uzenet-admin-server      |
| (Web-based Admin Panel)  |
+--------------------------+
```

---

## 🔐 Identity and Security

- **uzenet-identity**: Provides centralized SQLite-backed authentication over
  a private Unix socket. Production consoles authenticate with an ESP8266 TLS
  client key; Identity maps the certificate public-key digest to a user/device
  record and returns the per-user permission mask. Web passwords use scrypt.
- **uzenet-api/site + uzenet-enroll**: Production account creation is
  invitation-only. An administrator creates a random one-time forum/PM code;
  UNTool redeems it over a dedicated server-authenticated TLS endpoint,
  creates one pending account/device, installs the returned ESP8266 client
  certificate, and activates the account only after certificate proof. The same
  code resumes the exact pending bundle after interruption instead of creating
  another identity. Administrators can issue/revoke ACCOUNT invitations and
  additional-device invitations from the web dashboard; users can revoke one or
  all enrolled device certificates. Turnstile remains available for web account recovery, while
  public self-registration is disabled by the supported installer. Users can
  also validate and securely store their own Lichess `board:play` tokens.
- **Developer Upload Auth**: Long-password HTTP auth on port 9461 allows uploading of game-specific sidecar services.

---

## ⚙️ Installation and Startup

### Build on Linux

On Ubuntu/Debian, install the build libraries, then build from the repository root:

```sh
sudo apt-get install build-essential pkg-config python3 libmicrohttpd-dev \
  libssl-dev libwebsockets-dev libjson-c-dev libevent-dev zlib1g-dev \
  libcurl4-openssl-dev libsqlite3-dev libavcodec-dev libavformat-dev \
  libavutil-dev libswscale-dev libswresample-dev libicu-dev
make all
```

`./make-all.sh` runs the same build and also works from another directory.
`./make-all.sh --install-deps` installs the central `dependencies.txt` package
list first, including runtime and release tools. `install-uzenet-core.sh` installs
its own core dependency set unless dependency installation is disabled; individual
service installers expect their prerequisites to be installed already.

The default build excludes snapshot directories such as `uzenet-radio.before-info`
and four optional components: Phone, the old Emscripten bridge, SSH, and Doom bots.
The first three have incomplete legacy implementations; Doom bots require game
sources matching a packed ROM descriptor. Use `make WITH_OPTIONAL=1` to attempt
those builds, or `make SUBDIRS="uzenet-identity uzenet-room uzenet-radio"` to select
services. `make CONTINUE=1` reports all build failures and still exits nonzero.

Vendored uthash and miniz sources are included. To refresh them from the pinned
releases, run `make third_party`; the fetcher generates the complete two-file
miniz amalgamation, including its inflater and ZIP implementation.

Run `make test` for the service tests, or `make -C uzenet-radio test` for Radio.
When using a source copy containing old binaries, `make -B all` forces a fresh
Linux build and `make -B -C uzenet-radio test` rebuilds its test executables.

Each service includes:
- A `Makefile` with install/remove/status targets
- `install-*.sh` and `remove-*.sh` scripts
- Logs to `syslog` in a `fail2ban`-friendly format

For the supported public deployment, run `install-uzenet-core.sh`; it installs
Identity, Room, Radio, per-game Elo, Lichess, invitation enrollment, API, Caddy, and the
account/recovery website as one tested unit. Interactive installs can configure Cloudflare Turnstile directly;
the secret-key prompt is hidden. Existing servers can run
`sudo uzenet-configure-turnstile` to configure or rotate the keys safely.
The core install also retains an account security audit and runs cached,
background GeoIP enrichment for previously unseen public signup/login
addresses. Use `sudo uzenet-account logins` or
`sudo uzenet-account audit` to inspect it. The supported core installer also
installs `uzenet-backup`, `uzenet-restore`, and `uzenet-integrity`; see
[`BACKUP_RESTORE.md`](BACKUP_RESTORE.md) for coherent SQLite/ROM backups,
release-file reconciliation, and disaster recovery.

All other services can be installed or removed similarly.

A universal `administer-users.sh` dialog script is included for user/dev management.

---

## 🌐 Core Services and Roles

| Service            | Description |
|--------------------|-------------|
| **uzenet-identity** | Verifies all users across services. Supports guest, registered, and developer roles. |
| **uzenet-room**     | Chatrooms, matchmaking, command relays, TCP bridge negotiation. |
| **uzenet-radio**    | Streams audio using FFmpeg (15.72kHz mono) to Uzebox. |
| **uzenet-lichess**  | Permission-checked tunnel 6 sidecar for Lichess Board API games. |
| **uzenet-lynx**     | Converts web pages to text using `lynx` and streams updates. |
| **uzenet-irc**      | Maps Uzebox terminals to IRC channels and users. |
| **uzenet-fatfs**    | Acts as a remote SD card; FAT-compatible file API over UART. |
| **uzenet-zipstream**| Unzips and streams compressed files over HTTP/TCP with no temp files. |
| **uzenet-sim**      | Handles deterministic logic loops for turn-based or lockstep games. |
| [**uzenet-doom-bots**](uzenet-doom-bots/README.md) | Optional native MegaDoom workers; join existing matches, punch UDP, and yield bot seats to humans. |
| **uzenet-score**    | Persists authenticated per-ROM/category high scores plus per-ROM Elo ratings, W/L/D records, and immutable rated-match history. |
| **uzenet-metrics**  | Tracks and exposes internal metrics for debugging. |
| **uzenet-admin**    | Web interface for identity and permission management. |

See [`UNIFIED_DISPATCHER_COMPATIBILITY.md`](UNIFIED_DISPATCHER_COMPATIBILITY.md)
before attempting to combine this legacy RSVP/tunnel server with the separate
`UZNT` unified-dispatcher prototype.

---

## 🧑‍💼 Admin and Developer Flow

- Founders: Server-designated accounts with every permission. Their privileges cannot be modified through the web or normal grant/revoke commands.
- Admins: Accounts with `admin.access`. Admins and founders can toggle individual privileges for any non-founder account, including granting or revoking administrator access.
- Developers: Accounts with `developer.upload` can upload custom game-specific sidecars.

Bootstrap the first founder locally with `sudo uzenet-account make-founder DISPLAY_NAME`. Founder designation is intentionally not exposed by the web API. The administration page is available at `/admin`.

### Live operations dashboard

`/admin` also contains live Room and Radio operations panels.  The API reads
short-lived JSON snapshots written under `/run/uzenet`; stale snapshots are
shown as stale rather than being presented as current state.  Room exposes
connected users, exact eight-byte ROM IDs, certificate/legacy authentication,
TCP/UDP readiness, RSVP/match state, source IPs, per-tunnel traffic and denied
frames.  The updater snapshot records the client build reported for each ROM
and the API compares it with the current official catalog build, so connected
clients can be marked Current, UPDATE, or DEV immediately after a catalog
change.  Radio adds stream/search state, station metadata, adaptive quality,
buffer feedback, reconnect/audio-age diagnostics and curated-station health.

Admins/founders may restart one active Radio source worker from this panel.  The
POST action is CSRF protected, audited as `admin.radio_restart`, and talks only
to Radio's local `/run/uzenet/radio-control.sock`; it does not expose arbitrary
Radio commands or stream source URLs to the web process.

**Upload Flow**:
1. Admin marks user as authorized for game `XYZGME01`
2. Developer uses `curl` + HTTP Basic Auth to upload binary sidecar to port 9461.

---

## 📑 Notes

- Each service includes its own `README.md` with details.
- Service interactions rely on text-based protocols.
- Clients may share UART connections using a simple session state machine in `uzenetCore`.

## Forum invitation / UNTool enrollment

The supported deployment uses invitation-only account creation. An administrator
creates a one-time code with:

```sh
sudo uzenet-account invite DISPLAY_NAME
```

The code is shown once and can be sent by forum PM. The user enters only that
code in UNTool under **Enroll / Repair UzeNet**. Normal enrollment runs on
dedicated TCP **34568**, authenticated by the UzeNet enrollment CA. The installer
generates the public ESP trust image at `/etc/uzenet/enrollment/UZCA.BIN`; copy
that file to the SD-card root. Never copy the enrollment CA/server private keys.
Routine enrollment-server certificate renewal keeps that trust root unchanged.
During the rare root-CA rotation window, current UNTool may also fall back to a
temporary TCP **34569** bridge carrying the replacement root.

Invitation state is `new -> enrolling -> active`. During `enrolling`, retries
return the exact same temporary credential bundle. The account remains pending
until the ESP reconnects with the new client certificate. That certificate
proof activates both the account and invitation. Temporary server-generated
private-key bundles are mode 0600 and are deleted after activation/expiry.

The authenticated admin dashboard provides the normal invitation workflow,
including an **Invite another device** action for active users. DEVICE invitations
create only another certificate/device and preserve the account's recovery code.
The equivalent administrative commands are:

```sh
sudo uzenet-account invites
sudo uzenet-account invites --all
sudo uzenet-account invite-revoke INVITE_ID
```

Public self-registration remains available in the API only when explicitly run
with `UZENET_REGISTRATION_MODE=open`; `install-uzenet-core.sh` writes
`UZENET_REGISTRATION_MODE=invite` for production. Turnstile is therefore used
for web recovery without reopening account creation.

## Bootable Ubuntu Server 26.04 UzeNet installation ISO

`iso-builder/` builds a reproducible AMD64 Ubuntu Server 26.04 LTS ISO with a
separate **Install UzeNet Server** boot entry. Ubuntu's normal network, storage,
identity, SSH, and other installer screens remain interactive; the completed
Ubuntu installation contains the matching UzeNet source and an optional offline
copy of the approved ESP-AT firmware cache. After reboot, `sudo uzenet-setup`
collects the deployment-specific public hostname and certificate email and runs
the normal supported core installer. The stock Ubuntu Server boot entry is kept
unchanged as a fallback. See [`iso-builder/README.md`](iso-builder/README.md).

Host-side builder checks that do not download the Ubuntu ISO are available with:

```sh
make iso-test
```

## ESP certificate / automatic boot connection

UzeNet clients use the certificate/autolink bootstrap; normal ROMs contain
neither the preferred host nor a reusable account credential. See
[`UZENET_ESP_BOOTSTRAP.md`](UZENET_ESP_BOOTSTRAP.md).

Relevant source directories:

- `uzenet-cert/` — manual certificate generation/inspection tools.
- `uzenet-uzebox-client/` — minimal Uzebox raw saved-TLS readiness/ROM-identify
  client for stock ESP-AT 2.3.
- `uzenet-sim/uzenet-cert-client.py` — PC-side TLS/certificate client for
  association and certificate-only login testing without hardware.

UNTool remains the owner of persistent ESP UART configuration. It writes a
9600-baud default; individual games may change only the current UART rate.

## Official latest ROM set

UzeNet stores one selected current official ROM release for each exact 8-byte
Room ROM ID. The Room ID is the stable game identity sent by
`UN_CMD_ROM_IDENTIFY`; it does not need to change when a newer build is
published. Each release also has a 32-bit build number used for machine update
checks. Administrators and founders manage the catalog from `/admin`: they can
upload a newer release, edit metadata/release notes, publish or unpublish a
title, download/select retained historical releases, prune non-current history,
or permanently delete the catalog entry. Normal replacement uploads must use a
build higher than every retained release, preventing build-number reuse after a
rollback.

By default, authenticated users with `roms.download` or `updater.use` can browse `/roms.html`.
Admins can optionally enable published ROM downloads without sign-in in the ROM administration panel.
See [ROM release management](ROM_RELEASE_MANAGEMENT.md#public-web-downloads).
The API provides the current catalog at `/api/roms`, exact Room-ID lookup at
`/api/roms/by-id/<16-hex-digits>`, individual downloads, and
`/api/roms/latest.zip`. The ZIP includes `MANIFEST.JSON` format 3 with Room IDs, builds,
versions, release notes, file sizes, and SHA-256 hashes. Valid `.uze` entries are also exposed
through the `uzenet-roms` sidecar on Room tunnel 5; `.hex`/`.bin` remain web-only.
Running clients can query `[0x01][room_rom_id:8][local_build_le32]` without
downloading the catalog.

The actual UzeSpy client uses tunnel 5 plus a recovery-slot/journal transaction; see [`UZENET_UZESPY_ACTUAL_CLIENT.md`](UZENET_UZESPY_ACTUAL_CLIENT.md).

### Shared match replays

CUzeboxEX's **SHARE A REPLAY** uploads a netplay match replay (`.cmr`) with
`POST /api/replays` (the file as `application/octet-stream`, no sign-in needed).
The API checks its header, stores it under `/var/lib/uzenet/replays`, and
answers 201 with the replay's `id`, what the header says (game CRC and name,
players, CUzeboxEX version) and `url`, `/emu_lobby/?replay=<id>`: the lobby
page plays it in the browser emulator, loading the game from the library by
its CRC or asking for the visitor's copy. `GET /api/replays/<id>` gives the
description and `GET /api/replays/<id>/file` the file. Limits, all settable in
the environment: 4 MB a replay (`UZENET_REPLAY_MAX_BYTES`), 1 GB in all
(`UZENET_REPLAY_MAX_TOTAL_BYTES`; full means 507 until replays expire), 20
uploads an hour from one address (`UZENET_REPLAY_UPLOADS_PER_HOUR`), and 90
days (`UZENET_REPLAY_TTL_DAYS`) unless the uploader was signed in.

Participating UZE clients may embed the 20-byte release marker
`UZROMID1 + room_rom_id[8] + build_le32`. `uzenet-uzebox-client/uzenet_rom_identity.h`
is the canonical AVR declaration and `tools/uzenet_rom_metadata.py` validates
`official-rom.json`. The API has a cross-language regression against the same
magic/size and verifies that a marked binary identity/build exactly match the
administrator's catalog fields. Older UZE files without the marker remain
supported for migration.

ROM payloads are stored outside the web root under `/var/lib/uzenet/roms` by
default. Replacing an entry writes the new payload before atomically selecting
it as current; the prior verified file is retained in `official_rom_releases`
until an administrator explicitly prunes it or deletes the whole title.
Add/update/publish/unpublish/release-select/release-delete actions are recorded in
the permanent audit log.


### Enrollment certificate lifecycle

`sudo uzenet-enrollment status` reports the current enrollment root and TLS leaf.
The leaf is checked weekly and renewed under the same root when within 60 days of
expiry, so normal leaf renewal does not replace `UZCA.BIN`. Root replacement is
an explicit overlap/cutover operation; see `UZENET_ESP_ENROLLMENT.md`. Client
certificates become renewal candidates 180 days before expiry. An administrator
can issue a replacement/recovery PM code without requiring the old client
certificate to work.

Signup email verification: see [Signup email configuration](SIGNUP_EMAIL.md).
