# Uzenet Browser website preview

Serve the files listed in `manifest.json` at `/try/browser/` on the Uzenet site.
The page loads the current published `UZWEB001` cartridge from `/api/roms`,
verifies its complete size and SHA-256, and preserves the full padded UZE and
appended SD assets as `/user/roms/UZEBROWS.UZE` inside the emulator filesystem.
No separate console data file is distributed.

`app.js` creates an isolated IndexedDB database for this preview. It selects two
64 KiB SPI RAM banks, the resident bootloader, the transparent serial route,
9600 baud and Classic2x display. Classic2x retains the fine monochrome details
that the pinned emulator's default staged presentation can drop.

`uzenet.js` opens only `/browser/ws` with `uzeweb-v1`, using the ordinary
same-origin account/CSRF flow or an explicit **Browse as guest** action. An account needs both
`room.use` and `browser.use`; the bridge and Room independently enforce those
permissions. The page precheck provides a clear message before connecting.
Guest sessions receive a separate short-lived identity with browser/Room access
only, share the existing IP quota and four-session rendering cap, and lose their
certificate and permissions when disconnected. The existing guest switch can
disable them. The logging notice adds no separate browser agreement step.

`cuzebox.js` and `cuzebox.wasm` are rebuilt from the pinned UNOS source with
combined P1 joypad/mouse and P2 UzeBus keyboard. All three are active together.
Escape and F6 scan-code mappings are included. The page waits for the actual
cartridge's ready marker before configuring inputs. Runtime hashes are pinned
in `build.json`; `source.tar.gz` contains the exact applied GPL source and build
instructions. The input patch is included there for comparison to build 2.
Custom preview files are GPL-3.0-or-later; `LICENSE` provides the license text.
`frontend-source.tar.gz` contains the page sources and focused local test.

Type directly into an active field. Ctrl+L or F6 opens a URL, Enter saves/opens,
and Escape cancels/goes back. Mouse clicks open row actions; right-click goes
back. A connected gamepad stays active alongside the keyboard and mouse.

After changing a custom source file, regenerate both the source archive and
deploy manifest with:

```sh
python3 web-preview/frontend/prepare_assets.py
```

The asset preparation helper validates each runtime/source hash before making
the publication manifest. It only lists eight explicit public files. Tests,
screenshots, proof JSON, private source inputs and caches are not public assets.

From the UzenetBrowser checkout, test the real WASM and AVR cartridge:

```sh
make
node web-preview/frontend/test_frontend.cjs
```

Set `UZE_PLAYWRIGHT_MODULE` to a Playwright package directory if it is installed
elsewhere. The test needs its matching Chromium headless shell and local
subprocess/listener support. `UZE_BROWSER_PROJECT` overrides the source checkout
location when testing the standalone frontend source archive.

The fixture websocket is deliberately local and synthetic. It checks cartridge
boot, bundled SD assets, mixed row modes, actual AVR UART/AT bootstrap, the
`uzeweb-v1` handshake, and sign-in/permission rejection. It never reads account
credentials. The separate bridge/Room acceptance suite checks the authenticated
TLS route; this local test makes no claim about physical hardware.


The current server prepares inline color previews between 64-column text
paragraphs and retains the larger picture view. The build 3 cartridge and exact
WASM are compatible with this update. Current server source has its own immutable
download linked in the footer. Outbound connection metadata is stored in compact,
rotating files with configurable space and age limits for abuse investigations.
