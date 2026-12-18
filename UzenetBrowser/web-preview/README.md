# Website emulator preview

The dedicated page at https://uzenet.us/try/browser/ runs the official
`UZWEB001` cartridge in CUzeboxEX WebAssembly. It fetches the current catalog
entry and verifies the complete UZE size and SHA-256 before loading it.
The cartridge retains its appended assets; no second SD file is required.

The preview requires a signed-in account with `room.use` and `browser.use`.
It uses `uzeweb-v1` on the existing same-origin `/browser/ws` connection.
`UzewebCommands` permits only the exact browser identity, the connection ping,
and bounded version 2 requests on channel 11. Authentication, CSRF checks,
temporary device registration, TLS to Room, and permission rechecks use the
existing bridge mechanisms. Guests and unrelated service/game commands are
rejected. No account permission is added by deployment.

`prepare_bridge.py` applies a narrow, anchor-checked addition to the inspected
production bridge. The staged bridge preserves its existing game, UNOS and
UzeSpy routes. The operational baseline is kept out of published archives.
The unchanged UzeSpy module is included beside the bridge for source and test
completeness. Other bridge/API dependencies come from the shared Uzenet tree.

`frontend/manifest.json` lists the exact public page/runtime files and their
hashes. The emulator JS, WASM, and exact GPL source archive derive from the pinned
UNOS build and are rebuilt with a combined pad/mouse device and UzeBus keyboard.
The cartridge signals readiness before the page configures peripherals, so the
resident bootloader can finish normally. The page supplies its own storage namespace,
SPI RAM profile, browser-only connection UI, and controls. This executes AVR
code and models UART reception; it does not qualify physical video, ESP Wi-Fi,
or electrical serial timing.

Checks:

```sh
python3 web-preview/bridge/test_uzeweb_gateway.py
web-preview/.venv/bin/python web-preview/test_bridge_e2e.py
node web-preview/frontend/test_frontend.cjs
node web-preview/test_browser_e2e.cjs
node web-preview/test_public.cjs
```

The last command checks the deployed public page. The fixture needs Pillow
and websockets 12.0; the frontend test needs
Playwright and Chromium. It creates temporary API accounts, Identity and Room
daemons, TLS fixtures, and a local browser sidecar. It never accesses production
account data or credentials. The frontend test runs the actual WASM and UZE.
The combined browser test uses that emulator through the real bridge,
Identity and Room, checks the downloaded picture bytes against SPI RAM,
and navigates a public HTTPS page.

Deployment uses `deployment/upgrade_preview.py` to stage and test a fresh
release, replace only the bridge route and browser project link, install the
new static page, and restart the two browser services. Previous files and links
are retained for rollback. Room, Identity, API configuration and existing
emulator pages remain in place.

Build 3 tests joypad activation, UzeBus key navigation and direct typing, and
mouse movement/clicks through the real GPIO path. The input reader and compact
set-2 decoder derive from UzeMOD's player_common implementation. All inputs
remain active together. The server allows four authenticated sessions; no game
match is created. See concurrency/health.py for the four-Chromium isolation and
capacity check under production service constraints.


The inline-image server update retains the build 3 cartridge and exact WASM.
The home page now includes an eight-row inline preview; the real AVR test checks
all 4,608 inline bytes in SPI RAM while text above/below remains in mono mode.
Browser helper/proxy egress uses the new bounded, durable connection log. Its
configuration is independent of the older general Uzenet audit collector.
