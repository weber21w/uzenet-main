# Website emulator frontend

The dedicated `/try/browser/` page is ready under `web-preview/frontend/`.
It loads the current published UZWEB001 release from `/api/roms`, verifies its
entire size/SHA-256, and keeps the complete padded cartridge plus appended SD
assets as `/user/roms/UZEBROWS.UZE`. The bundled asset loads in the real AVR.

The websocket protocol is `uzeweb-v1` on `/browser/ws`, using the existing
same-origin sign-in/CSRF flow. Both `room.use` and `browser.use` are required.
There is no guest path. Timed cartridge ESP resets preserve the authenticated
bridge connection; the server independently enforces permissions.

The existing UNOS emulator assets are reused byte-for-byte and hash-pinned:

| Asset | SHA-256 |
| --- | --- |
| cuzebox.js | c132c479fe09219fbb0ad388cf6f7e54250e50492814015443698c874779ee7d |
| cuzebox.wasm | e627871bba6364628bc9bd65714f356b43ab843acab56152245b4cb808d11cf3 |
| source.tar.gz | fa7142eb6a1f97e29c8c3c3982b67965f3c06ccd56fd7a81163b4ffaba620415 |

No WASM rebuild is required. The actual IndexedDB namespace is isolated as
`/uzenet-browser/user`, preserving other emulator pages' database. Its profile
forces two 64 KiB SPI RAM banks, resident bootloader, transparent serial route,
9600 baud and Classic2x. Visual inspection showed that the old runtime's staged
presentation drops fine monochrome details; Classic2x keeps the text readable.

The deploy manifest is `frontend/manifest.json`: `protocol`, `room_rom_id`, and
`public_files` as a filename-to-SHA-256 mapping. Exactly eight files are public:
index.html, app.js, uzenet.js, cuzebox.js, cuzebox.wasm, build.json,
source.tar.gz, and frontend-source.tar.gz. The archives respectively contain
the exact reused emulator source and the custom frontend/GPL license/tests.
Proof PNG/JSON and test executables are excluded. Run
`python3 web-preview/frontend/prepare_assets.py` after any source change.

`node web-preview/frontend/test_frontend.cjs` passed on the actual pinned WASM
and current development cartridge: full UZE checksum, bundled SD asset,
mixed Mode748 row descriptors, real AVR AT bootstrap to LINK_ONLINE at 9600,
`uzeweb-v1`/UZWEB001 websocket identification, actual storage isolation,
dynamic catalog source link, and sign-in/permission rejection before websocket
creation. No page errors. A Classic2x screenshot was inspected.

This test intentionally uses a fixture websocket; root owns the separate real
Identity/Room/bridge acceptance fixture. It reads current release metadata,
so root can rerun it after the final Build 2 ROM is frozen. Physical hardware
qualification remains separate. Static frontend sources/assets are now frozen.
