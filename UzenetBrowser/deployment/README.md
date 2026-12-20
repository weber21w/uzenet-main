# Production browser upgrade

This directory prepares a narrow update to the existing Uzenet server. It does
not invoke the full stack installers: those can rewrite units, certificate
settings and other existing deployment state.

Upload the `UzenetBrowser/` project plus the minimal shared integration patch.
Apply the shared patch against the actual production sources, preserving
production changes; do not overwrite shared files with local whole-file copies.
Runtime configuration, account databases, certificates and existing releases
stay on the server. No database migration or permission grant is required;
`browser.use` remains explicit, with the existing founder policy unchanged.

Confirm source, binary, API and site paths from a read-only server inventory.
Build Room and Identity in an isolated directory. Prepare the browser runtime
in a new release and check Chromium as the dedicated `uzenet-web` user before
switching services. Retain rollback copies of every changed source, deployed
file and binary. Replace files atomically and restart Identity, Room, API and
the dedicated browser service in dependency order. Radio and UNOS stay
installed; their Room connections reconnect after the Room restart.

`runtime_health.py` checks a real local HTML page, JavaScript execution,
eight-color image encoding and optional Room socket access. Run it through a
transient systemd unit with the production service's user and sandbox settings.
Chromium sandboxing is explicitly enabled. It creates no browsing account and
reads no credentials.

`upgrade.py` is frozen for the verified Ubuntu 24.04 server inventory. It keeps
global Node 18 unchanged and installs a checksum-verified official Node 24.24.0
under `/opt/uzenet/runtimes/node-v24.24.0`. Playwright 1.64.1 browser binaries
are installed root-owned under `/opt/uzenet/runtimes/playwright-1.64.1/browsers`.
The browser account can read but cannot replace these binaries. Its private
home/cache remain `/var/lib/uzenet-web` and `/var/cache/uzenet-web`.

The rendered unit uses group `uzenet` for the existing Room socket, permits four
browser sessions, and sets MemoryHigh=768M / MemoryMax=896M / TasksMax=1024. A runtime canary runs
under the same principal and systemd sandbox before activation, testing local
JavaScript/image rendering, public HTTPS and Room socket access. If AppArmor
blocks Chromium's namespaces, the helper installs a parser-validated profile
for the exact root-owned Chromium executables only, reruns the canary, and
tracks the profile for rollback. It never relaxes a global namespace sysctl.

Run on the server as root after uploading the reviewed project, production
source dependencies, seven overlay files and their remote-baseline manifest:

```sh
python3 UzenetBrowser/deployment/upgrade.py prepare \
  --candidate /path/to/authoritative-source \
  --project /path/to/UzenetBrowser \
  --shared /path/to/shared \
  --manifest /path/to/overlay-manifest.json \
  --release /opt/uzenet/releases/uzebrowser-20261214-build1 \
  --install-system-deps
python3 UzenetBrowser/deployment/upgrade.py activate \
  --release /opt/uzenet/releases/uzebrowser-20261214-build1
```

Preparation verifies the uploaded overlay checksums and the actual installed
API/site baselines against the reviewed manifest. Native sources are copied
from the authoritative Room release into the new release; its Makefile and
feature flags are retained. Previous source releases are never changed.
Activation also rejects any runtime file modified since preparation.

On failure during activation, narrow runtime files, unit and browser link are
restored automatically. Manual rollback uses the same helper with `rollback`
and `--release`. The rollback never restores or rewinds an account database.
New downloaded runtimes, additive OS libraries and the dedicated account are
retained, while any newly installed AppArmor profile is reverted. A prepared
release that was never activated can be cancelled with `rollback` without
restarting the existing services.

The runnable release must stay under `/opt/uzenet`, because ProtectHome hides
`/home/ubuntu` even when reached through a symlink. Payload/build uploads may
remain under `/home/ubuntu/releases`. The official ROM publishing step is
separate and continues to require only the single padded `.uze`.

Local safety checks: `python3 deployment/test_upgrade.py`. No SSH, server
installation or activation is performed by those tests or by preparing these
files.

## Website emulator update

Build 2 uses `upgrade_preview.py` after the build 1 Room/Identity integration
is installed. The new project reuses the previous release's pinned Python and
Node dependencies and the existing root-owned Chromium runtime. Preparation
checks the live bridge baseline, both installed Playwright package versions,
Pillow and Node versions, and every file in the frontend's eight-file manifest.
It then runs the same service-account Chromium/HTTPS/Room canary.

```sh
python3 UzenetBrowser/deployment/upgrade_preview.py prepare \
  --project UzenetBrowser --frontend frontend --bridge bridge \
  --previous /opt/uzenet/releases/uzebrowser-20261214-build1 \
  --release /opt/uzenet/releases/uzebrowser-20261214-build2
python3 UzenetBrowser/deployment/upgrade_preview.py activate \
  --release /opt/uzenet/releases/uzebrowser-20261214-build2
```

Activation replaces only the bridge source and its new channel validator,
switches the canonical project link, installs `/try/browser/`, and restarts
`uzenet-web` and `uzenet-browser`. Room, Identity, API and Caddy need no restart.
Automatic rollback restores the previous links and bridge files on failure.
Manual rollback uses the same helper with `rollback --release ...`; official
ROM publication remains a separate audited catalog operation.

`build_preview_payload.py` packages an explicit source allowlist, the reviewed
publication stage, and the pinned public frontend. Its checksum manifest is
verified after upload. Existing production configurations, account grants,
credentials and databases are never included in the payload.

Local helper checks: `python3 deployment/test_upgrade_preview.py`.

For subsequent frontend upgrades, pass --update-existing during preparation and
pin the installed gateway hash in bridge/baseline.json. This verifies the old
frontend link and preserves unrelated bridge changes. Build 3 retains the
four-session production unit. concurrency/health.py verified four distinct
Chromium contexts, private form state, cross-account token rejection, and a
busy response to a fifth user; observed memory use was about 640 MiB.


Server-only payloads can use build_preview_payload.py --server-source with an
exact source_members archive instead of --publication. They retain the official
single UZE and its catalog/history. The inline-image release adds an immutable
current-server source download beside the existing cartridge source link.
upgrade_preview.py restarts only uzenet-web when both bridge files are identical;
no Room or shared bridge restart is needed for this update. Its runtime canary
checks durable connection logging with a disposable operator identity as well
as Chromium and Room access. Preserve browser-log.json if already configured.

## Guest preview update

`guest-access/deploy.py` applies the later gateway/frontend-only guest update.
It verifies two installed gateway modules and all eight prior/new frontend
hashes, runs disposable guest policy tests, retains rollback files, switches
the preview to `/opt/uzenet/releases/uzebrowser-20261215-guests/frontend`, and
restarts only `uzenet-browser`. The canonical browser runtime remains at the
inline-image release; the complete UZE, Room, Identity and `uzenet-web` do not
change. Treat runtime and frontend release paths separately for subsequent
upgrades. No global guest setting or IP limit is changed by this update.

The exact gateway source has its own immutable public download. The guest
preview uses the existing guest switch/quota and four-session rendering cap,
requires no new browser agreement, and retains the logging notice. See
`guest-access/README.md` and its deployment/public verification receipts.

For a subsequent runtime upgrade, `upgrade_preview.py prepare` accepts
`--previous-frontend` to pin that separately deployed frontend directory while
`--previous` still pins the canonical browser runtime. Both link states and
the installed bridge/gateway hashes remain guarded through activation. An
unchanged bridge restarts only `uzenet-web`; guest policy remains in place.
